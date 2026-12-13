//===- RMInstrInfo.cpp - RM Instruction Information -------*- C++ -*-===//
#include "RMInstrInfo.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/RegisterScavenging.h"

using namespace llvm;

#define GET_INSTRINFO_CTOR_DTOR
#include "RMGenInstrInfo.inc"

RMInstrInfo::RMInstrInfo(const RMSubtarget &STI)
    : RMGenInstrInfo(STI, *STI.getRegisterInfo(), RM::ADJCALLSTACKDOWN,
                      RM::ADJCALLSTACKUP, 0, RM::RET),
      RegisterInfo() {}

void RMInstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                              MachineBasicBlock::iterator Position,
                              const DebugLoc &DL, Register DestinationRegister,
                              Register SourceRegister, bool KillSource,
                              bool RenamableDest, bool RenamableSrc) const {
  if (!RM::GPRRegClass.contains(DestinationRegister, SourceRegister))
    llvm_unreachable("Cannot copy between special registers");
  BuildMI(MBB, Position, DL, get(RM::MV))
      .addReg(DestinationRegister, RegState::Define | getRenamableRegState(RenamableDest))
      .addReg(SourceRegister, getKillRegState(KillSource) | getRenamableRegState(RenamableSrc));
}

void RMInstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator Position,
    Register SourceRegister, bool IsKill, int FrameIndex,
    const TargetRegisterClass *RegisterClass, Register VReg,
    MachineInstr::MIFlag Flags) const {
  // SD 的操作数顺序：imm12(帧偏移, 待消解), 基址(sp), 被存的值
  BuildMI(MBB, Position, DebugLoc(), get(RM::SD))
      .addFrameIndex(FrameIndex)
      .addReg(RM::R18)
      .addReg(SourceRegister, getKillRegState(IsKill));
}

void RMInstrInfo::loadRegFromStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator Position,
    Register DestinationRegister, int FrameIndex,
    const TargetRegisterClass *RegisterClass, Register VReg,
    unsigned SubReg, MachineInstr::MIFlag Flags) const {
  BuildMI(MBB, Position, DebugLoc(), get(RM::LD), DestinationRegister)
      .addFrameIndex(FrameIndex)
      .addReg(RM::R18);
}

namespace {
bool isRMCondBranch(unsigned Opc) {
  return Opc == RM::BEQ || Opc == RM::BNE || Opc == RM::BLT ||
         Opc == RM::BGE || Opc == RM::BLTU || Opc == RM::BGEU;
}
} // namespace

// 分支分析：BranchFolding / MachineBlockPlacement / 尾合并依赖这些钩子。
// 未实现时 CoreMark 的机器基本块数比 RISC-V 后端多 ~55%、无条件跳转多 ~40%。
//
// 契约与编码约定：
//  * 条件分支（BEQ..BGEU）允许 fall-through；指令定义里 isBarrier=0。
//  * RET / BRIND 等无法用 "两路 + Cond" 描述的终止指令返回 true（不可分析），
//    否则 verifier 会按 fall-through 处理并报错。
//  * Cond 由本目标自定义：Cond[0] = 条件分支 opcode（Imm），
//    Cond[1]/Cond[2] = BEQ..BGEU 的两个比较寄存器。
//  * 从块尾向前扫描：先遇到 B 记为无条件目标，再遇到条件分支则把 B 的目标
//    记为 FBB、条件目标记为 TBB（即 [cond T][B F] 形态）。
bool RMInstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                MachineBasicBlock *&TBB,
                                MachineBasicBlock *&FBB,
                                SmallVectorImpl<MachineOperand> &Cond,
                                bool AllowModify) const {
  TBB = nullptr;
  FBB = nullptr;
  Cond.clear();

  bool HaveUncond = false;
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    if (!I->isTerminator())
      break; // 已越过分支指令，分析结束
    if (!I->isBranch())
      return true; // RET/BRIND 等：不可分析

    unsigned Opc = I->getOpcode();
    if (Opc == RM::B) {
      if (HaveUncond || !Cond.empty())
        return true; // 连续两条无条件分支：非常规形态，放弃
      TBB = I->getOperand(0).getMBB();
      HaveUncond = true;
      continue;
    }
    if (!isRMCondBranch(Opc))
      return true;
    if (!Cond.empty())
      return true; // 连续两条条件分支：放弃分析
    // 条件分支：[cond T] 单独出现时 FBB 为空（fall-through）；
    // 若下面还有一条 B，则它的目标成为 FBB。
    FBB = TBB;
    TBB = I->getOperand(2).getMBB();
    Cond.push_back(MachineOperand::CreateImm(Opc));
    Cond.push_back(MachineOperand::CreateReg(I->getOperand(0).getReg(), false));
    Cond.push_back(MachineOperand::CreateReg(I->getOperand(1).getReg(), false));
  }
  (void)AllowModify;
  return false;
}

bool RMInstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  if (Cond.empty() || !Cond[0].isImm())
    return true;
  unsigned Opc = Cond[0].getImm();
  unsigned NewOpc;
  switch (Opc) {
  case RM::BEQ:  NewOpc = RM::BNE;  break;
  case RM::BNE:  NewOpc = RM::BEQ;  break;
  case RM::BLT:  NewOpc = RM::BGE;  break;
  case RM::BGE:  NewOpc = RM::BLT;  break;
  case RM::BLTU: NewOpc = RM::BGEU; break;
  case RM::BGEU: NewOpc = RM::BLTU; break;
  default: return true;
  }
  Cond[0].setImm(NewOpc);
  return false;
}

// 删除块尾的分支指令（条件分支或 B），返回删除条数。
unsigned RMInstrInfo::removeBranch(MachineBasicBlock &MBB,
                                   int *BytesRemoved) const {
  unsigned Count = 0;
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    unsigned Opc = I->getOpcode();
    if (Opc != RM::B && !isRMCondBranch(Opc))
      break;
    I->eraseFromParent();
    ++Count;
    I = MBB.end();
  }
  if (BytesRemoved)
    *BytesRemoved = Count * 4;
  return Count;
}

// 按 Cond 插入分支：Cond 空 = 无条件；FBB 非空 = 条件分支 + 无条件分支。
unsigned RMInstrInfo::insertBranch(MachineBasicBlock &MBB,
                                   MachineBasicBlock *TBB,
                                   MachineBasicBlock *FBB,
                                   ArrayRef<MachineOperand> Cond,
                                   const DebugLoc &DL,
                                   int *BytesAdded) const {
  unsigned Num = 0;
  if (Cond.empty()) {
    if (TBB) {
      BuildMI(MBB, MBB.end(), DL, get(RM::B)).addMBB(TBB);
      Num = 1;
    }
  } else {
    unsigned Opc = Cond[0].getImm();
    BuildMI(MBB, MBB.end(), DL, get(Opc))
        .add(Cond[1])
        .add(Cond[2])
        .addMBB(TBB);
    Num = 1;
    if (FBB) {
      BuildMI(MBB, MBB.end(), DL, get(RM::B)).addMBB(FBB);
      Num = 2;
    }
  }
  if (BytesAdded)
    *BytesAdded = Num * 4;
  return Num;
}
//===----------------------------------------------------------------------===//
// 分支放松（BranchRelaxation）
//===----------------------------------------------------------------------===//
//
// RM 的条件分支用 off12 字段编码位移（存 off/4），只能覆盖 ±2048 字节；
// JAL 用 off21（存 off/4），覆盖 ±4 MB。
//
// Embench nsichneu 的 benchmark_body 被完全展开成 16.6 KB 的单个函数，里面
// `beq r7, r0, <函数末尾>` 这类分支远远超出 off12。没有这些钩子时
// BranchRelaxation pass 根本不会运行（TargetInstrInfo 的默认实现是
// llvm_unreachable），于是 RMAsmBackend 的 fixup_rm_pcrel_12 直接把超范围
// 的位移 >>2 塞进 12 位字段——高位被截掉，跳转落到一个完全不相关的地址。
// 表现是 nsichneu 在 rmsim 上跑 20 亿步仍不结束。

// RM 的指令全是 4 字节定长（含 JAL/BEQ 等分支和控制指令），伪指令展开后
// 也都是 4 字节——唯一的例外是 LA_CG（Size 已在 .td 里声明为 12 字节）。
// BranchRelaxation 依赖这个长度累加基本块偏移，缺了它会拿到 ~0U。
unsigned RMInstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  if (MI.isBundle())
    return getInstBundleSize(MI);
  if (MI.isInlineAsm())
    return MI.getOperand(MI.getNumOperands() - 1).getImm() / 8;
  return get(MI.getOpcode()).getSize();
}

bool RMInstrInfo::isBranchOffsetInRange(unsigned BranchOpc,
                                        int64_t BrOffset) const {
  // 编码里存的是 off/4，所以先折算成字再判位数。
  if (BrOffset % 4 != 0)
    return false;
  int64_t Words = BrOffset / 4;
  switch (BranchOpc) {
  case RM::B:
  case RM::BL:
  case RM::JAL:
    return isInt<21>(Words);
  case RM::BEQ:
  case RM::BNE:
  case RM::BLT:
  case RM::BGE:
  case RM::BLTU:
  case RM::BGEU:
  case RM::TBZ:
  case RM::TBNZ:
    return isInt<12>(Words);
  default:
    return true;
  }
}

MachineBasicBlock *RMInstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  // BranchRelaxation 会对块尾的终止指令调用这个钩子；RM 的 RET / BRIND 是
  // 没有目标块的间接跳转，直接返回 nullptr（调用方自己判空）。
  switch (MI.getOpcode()) {
  case RM::BEQ:
  case RM::BNE:
  case RM::BLT:
  case RM::BGE:
  case RM::BLTU:
  case RM::BGEU:
  case RM::TBZ:
  case RM::TBNZ:
    return MI.getOperand(2).getMBB();
  default:
    break;
  }
  // B / BL / JAL：目标块是最后一个 MBB 操作数。
  for (unsigned i = MI.getNumOperands(); i != 0; --i)
    if (MI.getOperand(i - 1).isMBB())
      return MI.getOperand(i - 1).getMBB();
  return nullptr;
}

// 只有无条件分支超出 JAL 的 ±4 MB 才会走到这里——正常函数（包括完全展开的
// 十几 KB 内联体）永远不会。仍然实现出来，免得 BranchRelaxation 落到默认的
// llvm_unreachable。做法：把目标块地址物化进一个临时寄存器，再 brind。
void RMInstrInfo::insertIndirectBranch(MachineBasicBlock &MBB,
                                       MachineBasicBlock &DestBB,
                                       MachineBasicBlock &RestoreBB,
                                       const DebugLoc &DL, int64_t BrOffset,
                                       RegScavenger *RS) const {
  assert(RS && "RegScavenger required for long branching");
  assert(MBB.empty() && "new block should be inserted for expanding branch");

  MachineFunction *MF = MBB.getParent();
  MachineRegisterInfo &MRI = MF->getRegInfo();

  // 先用虚拟寄存器搭好序列，再用 scavenger 换成物理寄存器
  //（scavenger 不能作用在空块上，所以要先 BuildMI 再替换）。
  // 目标块的标号必须真的发出来：它是一个被间接引用的标签，不是分支指令的
  // 操作数，AsmPrinter 不会因为别的引用自动保留它。
  DestBB.setLabelMustBeEmitted();

  Register Scratch = MRI.createVirtualRegister(&RM::GPRRegClass);
  MachineInstr &LA = *BuildMI(MBB, MBB.end(), DL, get(RM::LA_CG), Scratch)
                          .addMBB(&DestBB);
  BuildMI(MBB, MBB.end(), DL, get(RM::BRIND)).addReg(Scratch);

  RS->enterBasicBlockEnd(MBB);
  Register Phys = RS->scavengeRegisterBackwards(
      RM::GPRRegClass, LA.getIterator(), /*RestoreAfter=*/false, 0);
  if (!Phys.isValid())
    report_fatal_error("RM: cannot scavenge a register for a long branch");
  RS->setRegUsed(Phys);
  MRI.replaceRegWith(Scratch, Phys);
  (void)BrOffset;
  (void)RestoreBB;
}
