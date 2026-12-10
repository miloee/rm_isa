//===- RMRedundantExtensionElim.cpp - drop redundant narrow extensions -*-===//
//
// RM 的约定：寄存器里的 i32 值恒为"符号扩展形态"（sext32）；i8/i16 运算后由
// SEXT_B / SEXT_H / ZEXT_B / ZEXT_H 规范化。合法化 + PHI 会让某些扩展变成
// 冗余（例如 loop 携带的 i8 值来自 lbu，高位已为零，再套一条 zext.b 没有
// 任何作用），而这类值在 DAG 层不可见（机器 SSA 的 PHI/CopyFromReg 挡住了）。
//
// 本 pass 在寄存器分配之前（机器函数仍是 SSA）做一次按虚拟寄存器的数据流：
//   * 每个 vreg 至多一个定义，所以"零扩展/符号扩展到多少位"是定义点的属性，
//     递归传播即可，不需要 CFG 迭代；
//   * 生产者：lbu(零 8) / lhu(零 16) / lwu(零 32) / lb(符 8) / lh(符 16) /
//     lw(符 32) / addiw(符 32) / zext.b(零 8) / zext.h(零 16) /
//     sext.b(符 8) / sext.h(符 16) / andi 掩码(零 popcount) / mv / phi(meet)；
//   * 消费：ZEXT_B 的源若已知零扩展到 ≤8 位就是恒等，其余类推；直接把使用
//     改到源寄存器并删掉指令（SSA 下一个定义，replaceRegWith 安全）。
//
//===----------------------------------------------------------------------===//

#include "RM.h"
#include "RMRedundantExtensionElim.h"
#include "RMSubtarget.h"
#include "RMTargetMachine.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/CodeGen/MachineDominators.h"
#include "llvm/InitializePasses.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

namespace {

enum class ExtKind { None, Zero, Sign };

struct ExtFact {
  ExtKind Kind = ExtKind::None;
  unsigned Width = 0; // 零扩展：值 < 2^Width；符号扩展：高 64-Width 位等于 bit[Width-1]

  bool operator==(const ExtFact &O) const {
    return Kind == O.Kind && Width == O.Width;
  }
  bool operator!=(const ExtFact &O) const { return !(*this == O); }
};

// 两个路径的公共事实：取更强的那一个。
static ExtFact meetFacts(ExtFact A, ExtFact B) {
  if (A.Kind == ExtKind::None || B.Kind == ExtKind::None)
    return ExtFact{};
  if (A.Kind == ExtKind::Zero && B.Kind == ExtKind::Zero)
    return ExtFact{ExtKind::Zero, std::min(A.Width, B.Width)};
  if (A.Kind == ExtKind::Sign && B.Kind == ExtKind::Sign)
    return ExtFact{ExtKind::Sign, std::min(A.Width, B.Width)};
  // M2 fix: Zero vs Sign meet must not produce a narrow Zero fact.
  // Counterexample: path A zero8 (0x00..0xff), path B sign16 of 0x80ff.
  // Meeting them as Zero8 would wrongly claim bits 8..15 are always zero.
  // Only width==1 is safe (0/1 is both zero1 and sign1); otherwise no fact.
  if (A.Kind == ExtKind::Zero && B.Kind == ExtKind::Sign && A.Width == 1 && B.Width == 1)
    return ExtFact{ExtKind::Zero, 1};
  if (B.Kind == ExtKind::Zero && A.Kind == ExtKind::Sign && B.Width == 1 && A.Width == 1)
    return ExtFact{ExtKind::Zero, 1};
  return ExtFact{};
}

// "ADDIW rd, rs, 0"（i32 的 sext.w）只被"只关心低 32 位"的消费者使用时是
// 冗余的：W 形式 ALU 指令自己会把结果规范化成 sext32，窄存储只写低 8/16/32
// 位，zext/sext.b/h 也只看低位。返回 true 表示 R 在这个指令里只以"低 32 位"
// 的身份被读。注意 SW/SH/SB 的基址操作数需要完整 64 位，不能算。
static bool readsOnlyLow32(const MachineInstr &MI, Register R) {
  // 允许的操作数下标（rs1 / rs2 都只看低 32 位的二元 W 指令；窄存储只写低位的
  // 值操作数；zext/sext.b/h 只看低 8/16 位）。SW/SH/SB 的操作数 1 是基址，
  // 需要完整 64 位，不能出现在这里。
  unsigned Lo = 0, Hi = 0;
  switch (MI.getOpcode()) {
  case RM::ADDW: case RM::SUBW: case RM::MULW: case RM::SLLW:
  case RM::SRLW: case RM::SRAW: case RM::DIVW: case RM::DIVUW:
  case RM::REMW: case RM::REMUW:
    Lo = 1; Hi = 2;
    break;
  case RM::ADDIW:
    Lo = 1; Hi = 1;
    break;
  case RM::SW: case RM::SH: case RM::SB:
    Lo = 2; Hi = 2;
    break;
  case RM::ZEXT_B: case RM::ZEXT_H: case RM::SEXT_B: case RM::SEXT_H:
    Lo = 1; Hi = 1;
    break;
  default:
    return false;
  }
  for (unsigned I = 0; I < MI.getNumOperands(); ++I) {
    const MachineOperand &MO = MI.getOperand(I);
    if (MO.isReg() && MO.getReg() == R && MO.isUse())
      return I >= Lo && I <= Hi;
  }
  return true;
}

class RMRedundantExtensionElim : public MachineFunctionPass {
public:
  static char ID;
  RMRedundantExtensionElim() : MachineFunctionPass(ID) {}

  StringRef getPassName() const override {
    return "RM redundant extension elimination";
  }

  bool runOnMachineFunction(MachineFunction &MF) override;
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<MachineDominatorTreeWrapperPass>();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

private:
  MachineRegisterInfo *MRI = nullptr;
  DenseMap<Register, const MachineInstr *> DefMI;
  DenseMap<Register, ExtFact> Facts;

  ExtFact factOfReg(Register R) const {
    auto It = Facts.find(R);
    return It == Facts.end() ? ExtFact{} : It->second;
  }
  ExtFact computeFact(const MachineInstr &MI) const;
};
} // namespace

char RMRedundantExtensionElim::ID = 0;

ExtFact
RMRedundantExtensionElim::computeFact(const MachineInstr &MI) const {
  switch (MI.getOpcode()) {
  case RM::LBU:  return {ExtKind::Zero, 8};
  case RM::LHU:  return {ExtKind::Zero, 16};
  case RM::LWU:  return {ExtKind::Zero, 32};
  case RM::LB:   return {ExtKind::Sign, 8};
  case RM::LH:   return {ExtKind::Sign, 16};
  case RM::LW:   return {ExtKind::Sign, 32};
  case RM::ADDIW: return {ExtKind::Sign, 32};
  case RM::ZEXT_B: return {ExtKind::Zero, 8};
  case RM::ZEXT_H: return {ExtKind::Zero, 16};
  case RM::SEXT_B: return {ExtKind::Sign, 8};
  case RM::SEXT_H: return {ExtKind::Sign, 16};
  // 比较结果恒为 0/1（i64 形式），已经满足 i32 的符号扩展规范形态。
  case RM::SLT: case RM::SLTU: case RM::SLTI: case RM::SLTIU:
  case RM::SEQZ: case RM::SNEZ:
    return {ExtKind::Zero, 1};
  case RM::ANDI: {
    // rd = rs & sext(imm11)：掩码形如 2^n-1 时结果是零扩展到 n 位。
    if (MI.getNumOperands() < 3 || !MI.getOperand(2).isImm())
      return ExtFact{};
    int64_t V = MI.getOperand(2).getImm();
    if (V <= 0)
      return ExtFact{};
    uint64_t M = (uint64_t)V;
    if ((M & (M + 1)) != 0)
      return ExtFact{};
    unsigned Bits = 64 - llvm::countl_zero(M);
    if (Bits >= 64)
      return ExtFact{};
    return {ExtKind::Zero, Bits};
  }
  case RM::MV:
  case TargetOpcode::COPY: {
    if (MI.getNumOperands() < 2 || !MI.getOperand(1).isReg())
      return ExtFact{};
    Register Src = MI.getOperand(1).getReg();
    return Src.isVirtual() ? factOfReg(Src) : ExtFact{};
  }
  case TargetOpcode::PHI: {
    ExtFact Acc;
    bool First = true;
    for (const MachineOperand &MO : MI.operands()) {
      if (!MO.isReg() || !MO.isUse())
        continue;
      Register R = MO.getReg();
      if (!R.isVirtual())
        return ExtFact{};
      auto It = Facts.find(R);
      if (It == Facts.end())
        return ExtFact{};
      if (First) {
        Acc = It->second;
        First = false;
      } else {
        Acc = meetFacts(Acc, It->second);
      }
      if (Acc.Kind == ExtKind::None)
        return ExtFact{};
    }
    return First ? ExtFact{} : Acc;
  }
  default:
    return ExtFact{};
  }
}

bool RMRedundantExtensionElim::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;
  // 调试开关：RM_NO_REDEXT=1 时整个 pass 不生效。
  if (getenv("RM_NO_REDEXT"))
    return false;
  MRI = &MF.getRegInfo();
  MachineDominatorTree &DT = getAnalysis<MachineDominatorTreeWrapperPass>().getDomTree();
  DefMI.clear();
  Facts.clear();

  // 机器 SSA：每个虚拟寄存器只有一个定义（PHI 也算定义）。
  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : MBB) {
      for (MachineOperand &MO : MI.operands()) {
        if (!MO.isReg() || !MO.isDef())
          continue;
        Register R = MO.getReg();
        if (!R.isVirtual())
          continue;
        if (!DefMI.insert({R, &MI}).second)
          DefMI[R] = nullptr; // 多定义：保守当未知
      }
    }
  }

  // 事实只会从常量型生产者向外传播，迭代到不动点即可（无 CFG 依赖）。
  bool Changed = true;
  for (unsigned Iter = 0; Changed && Iter != 64; ++Iter) {
    Changed = false;
    for (auto &KV : DefMI) {
      if (!KV.second)
        continue;
      ExtFact F = computeFact(*KV.second);
      if (F.Kind == ExtKind::None)
        continue;
      auto It = Facts.find(KV.first);
      if (It == Facts.end() || It->second != F) {
        Facts[KV.first] = F;
        Changed = true;
      }
    }
  }

  // 收集可删的扩展指令。
  SmallVector<MachineInstr *, 16> Dead;
  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : MBB) {
      unsigned Opc = MI.getOpcode();
      unsigned Need = 0;
      bool WantZero = false;
      switch (Opc) {
      case RM::ZEXT_B: WantZero = true; Need = 8; break;
      case RM::ZEXT_H: WantZero = true; Need = 16; break;
      case RM::SEXT_B: Need = 8; break;
      case RM::SEXT_H: Need = 16; break;
      default: continue;
      }
      if (MI.getNumOperands() < 2 || !MI.getOperand(1).isReg())
        continue;
      Register Dst = MI.getOperand(0).getReg();
      Register Src = MI.getOperand(1).getReg();
      if (!Dst.isVirtual() || !Src.isVirtual())
        continue;
      ExtFact F = factOfReg(Src);
      if (F.Kind == ExtKind::None || F.Width > Need)
        continue;
      if (WantZero ? (F.Kind != ExtKind::Zero) : (F.Kind != ExtKind::Sign))
        continue;
      Dead.push_back(&MI);
    }
  }

  // 关键：replaceRegWith 只改寄存器号，不会维护 kill 标志。被删扩展的源寄存器
  // 可能因此被标成"本块内最后一次使用"，而它后面（其它块）还有使用——机器
  // 校验器会报 "Virtual register killed in block, but needed live out"，寄存器
  // 分配器也可能据此提前复用寄存器造成错误代码。替换后统一清掉 kill 标志。
  SmallVector<Register, 16> Touched;
  for (MachineInstr *MI : Dead) {
    Register Dst = MI->getOperand(0).getReg();
    Register Src = MI->getOperand(1).getReg();
    // M1: replaceRegWith rewrites *all* uses, including PHI operands. A PHI
    // incoming register must be defined in a block dominating that predecessor.
    // Skip the deletion conservatively when it does not.
    auto It = DefMI.find(Src);
    const MachineInstr *SrcDef = It == DefMI.end() ? nullptr : It->second;
    bool Safe = true;
    if (SrcDef) {
      for (MachineInstr &U : MRI->use_nodbg_instructions(Dst)) {
        if (!U.isPHI())
          continue;
        for (unsigned I = 1; I + 1 < U.getNumOperands(); I += 2) {
          if (!U.getOperand(I).isReg() || U.getOperand(I).getReg() != Dst)
            continue;
          MachineBasicBlock *Pred = U.getOperand(I + 1).getMBB();
          if (!Pred || !DT.dominates(SrcDef->getParent(), Pred)) {
            Safe = false;
            break;
          }
        }
        if (!Safe)
          break;
      }
    }
    if (!Safe)
      continue;
    if (Dst != Src) {
      MRI->replaceRegWith(Dst, Src);
      if (!is_contained(Touched, Src))
        Touched.push_back(Src);
    }
    MI->eraseFromParent();
  }
  for (Register R : Touched)
    MRI->clearKillFlags(R);

  // 第二阶段：消掉只喂给"低 32 位消费者"的 ADDIW rd, rs, 0。
  // matrix_test 的矩阵下标链 (trunc i64 -> i32) 后接 addw 是典型形态。
  // 必须在第一阶段删完扩展指令之后做：那时使用集合才是最终的。
  SmallVector<MachineInstr *, 16> DeadSext;
  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : MBB) {
      if (MI.getOpcode() != RM::ADDIW || MI.getNumOperands() < 3)
        continue;
      if (!MI.getOperand(2).isImm() || MI.getOperand(2).getImm() != 0)
        continue;
      Register Dst = MI.getOperand(0).getReg();
      Register Src = MI.getOperand(1).getReg();
      if (!Dst.isVirtual() || !Src.isVirtual())
        continue;
      if (MRI->use_empty(Dst))
        continue; // 死定义留给后面的 pass
      // 源已经满足 i32 的符号扩展规范形态（0/1 的比较结果、或 sext32 生产者），
      // 这条 sext.w 就是恒等，与消费者无关。
      ExtFact SrcF = factOfReg(Src);
      // 零扩展：值 < 2^Width（Width<=31 时 bit31 必为 0，sext.w 才是恒等；
      // Width==32 时 bit31 可能为 1，sext.w 会把高 32 位补成 1，不是恒等）。
      // 符号扩展：值 = sext_W(x)，W<=32 时 bit63..bit31 全部等于 bit(W-1)，
      // 整个 64 位值本来就是"低 32 位的符号扩展"，sext.w 一定是恒等——
      // 所以 lh/lb 载入后接 addiw rd, rs, 0 也可以直接删掉。
      bool AlreadyCanonical =
          (SrcF.Kind == ExtKind::Zero && SrcF.Width <= 31) ||
          (SrcF.Kind == ExtKind::Sign && SrcF.Width <= 32);
      if (AlreadyCanonical) {
        DeadSext.push_back(&MI);
        continue;
      }
      bool AllLow32 = true;
      for (MachineInstr &U : MRI->use_nodbg_instructions(Dst)) {
        if (!readsOnlyLow32(U, Dst)) {
          AllLow32 = false;
          break;
        }
      }
      if (AllLow32)
        DeadSext.push_back(&MI);
    }
  }
  Touched.clear();
  for (MachineInstr *MI : DeadSext) {
    Register Dst = MI->getOperand(0).getReg();
    Register Src = MI->getOperand(1).getReg();
    MRI->replaceRegWith(Dst, Src);
    if (!is_contained(Touched, Src))
      Touched.push_back(Src);
    MI->eraseFromParent();
  }
  for (Register R : Touched)
    MRI->clearKillFlags(R);
  return !Dead.empty() || !DeadSext.empty();
}

FunctionPass *llvm::createRMRedundantExtensionElimPass() {
  return new RMRedundantExtensionElim();
}

