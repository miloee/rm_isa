//===- RMISelDAGToDAG.cpp - RM DAG->DAG pattern selection --*- C++ -*-===//
#include "RMISelLowering.h"
#include "RM.h"
#include "RMTargetMachine.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/CodeGen/SelectionDAGNodes.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Support/AtomicOrdering.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/Support/Debug.h"

using namespace llvm;

namespace {

// C11 顺序语义：amo/cas 指令没有 aq/rl 位，用 fence（顺序一致屏障）保守实现：
// release 型在操作前发 fence，acquire 型在操作后发 fence；acq_rel/seq_cst 两者
// 都发；monotonic/unordered 不发。load/store 同理（见 ATOMIC_LOAD/STORE）。
static bool rmAtomicNeedsRelease(AtomicOrdering O) {
  return O == AtomicOrdering::Release || O == AtomicOrdering::AcquireRelease ||
         O == AtomicOrdering::SequentiallyConsistent;
}
static bool rmAtomicNeedsAcquire(AtomicOrdering O) {
  return O == AtomicOrdering::Acquire || O == AtomicOrdering::AcquireRelease ||
         O == AtomicOrdering::SequentiallyConsistent;
}

class RMDAGToDAGISel : public SelectionDAGISel {
public:
  RMDAGToDAGISel(RMTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  void Select(SDNode *N) override;

  // 内联汇编的内存操作数（"m" 约束）必须由目标自己选。
  // 基类默认返回 true（失败），于是任何带 "m" 操作数的内联汇编都会报
  // "Could not match memory address. Inline asm failure!"。musl 里有 18 个
  // 文件踩到（va_list/alloca/FP 相关的内联汇编）。
  // RM 的访存地址就是单个基址寄存器 + 立即数，直接把地址 SDValue 透传即可。
  bool SelectInlineAsmMemoryOperand(
      const SDValue &Op, const InlineAsm::ConstraintCode ConstraintID,
      std::vector<SDValue> &OutOps) override;
};

class RMDAGToDAGISelLegacy : public SelectionDAGISelLegacy {
public:
  static char ID;
  RMDAGToDAGISelLegacy(RMTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISelLegacy(ID,
                                std::make_unique<RMDAGToDAGISel>(TM, OptLevel)) {}

  StringRef getPassName() const override { return "RM Instruction Selection"; }
};

char RMDAGToDAGISelLegacy::ID = 0;
} // namespace

INITIALIZE_PASS(RMDAGToDAGISelLegacy, "rm-isel", "RM Instruction Selection",
                false, false)

void RMDAGToDAGISel::Select(SDNode *N) {
  SDLoc DL(N);
  // 调试用：RM_ISEL_TRACE=1 时打印每个被选择的节点（定位 -O2 崩溃/未选择节点）。
  if (getenv("RM_ISEL_TRACE")) {
    const unsigned Op = N->getOpcode();
    errs() << "SELECT op=" << Op;
    if (Op < ISD::BUILTIN_OP_END)
      errs() << " name=" << N->getOperationName(nullptr);
    else
      errs() << " TARGET";
    errs() << " nops=" << N->getNumOperands() << "\n";
  }
  if (N->isMachineOpcode() || N->getOpcode() == ISD::Register) {
    N->setNodeId(-1);
    return;
  }
  auto Fail = [&](const char *msg) {
    errs() << "RM ISel: cannot select node (" << msg << "): ";
    N->print(errs(), CurDAG);
    errs() << "\n";
    report_fatal_error("RM ISel: cannot select node");
  };
  // 常量物化：按"指令数最短"选择编码，而不是固定套路。
  // 规则（与 ISA 编码一致）：
  //   lu12i rd, q   -> rd = sext(q[17:0]) << 12
  //   addi  rd, rd, r -> rd += sext(r[10:0])
  //   slli  rd, rd, k -> rd <<= k
  // 1) 0：一条 addi rd, r63, 0；
  // 2) |V| 能用 lu12i + 最多 3 条 addi 表示（Q 落在 18 位范围）；
  // 3) 32 位形式：V == sext32(V32) 或 zext32(V32)，先用上面 2) 物化 V32，
  //    zext 再补 slli/srli 32（符号扩展由 lu12i 自带的 sext 直接给出）；
  // 4) 移位因式分解：V == W << k（k=cttz），物化 W 再 slli k；
  // 5) 兜底：从最高非零 12 位组开始，逐组 slli 12 + addi 块。
  std::function<SDValue(uint64_t, MVT)> MaterializeConst;
  MaterializeConst = [&](uint64_t Bits, MVT VT) -> SDValue {
    int64_t V = (int64_t)Bits;
    int64_t Q = V >= 0 ? V / 4096 : -((-V + 4095) / 4096);
    int64_t R = V - Q * 4096;
    if (R >= 2048) { ++Q; R -= 4096; }
    auto TC = [&](int64_t v) { return CurDAG->getTargetConstant(v, DL, MVT::i64); };
    auto MkLU = [&](int64_t imm) {
      return SDValue(CurDAG->getMachineNode(RM::LU12I, DL, VT, TC(imm)), 0);
    };
    auto MkADDI = [&](SDValue Base, int64_t imm) {
      SDValue O[] = {Base, TC(imm)};
      return SDValue(CurDAG->getMachineNode(RM::ADDI, DL, VT, O), 0);
    };
    auto MkSLLI = [&](SDValue Base, int64_t imm) {
      SDValue O[] = {Base, TC(imm)};
      return SDValue(CurDAG->getMachineNode(RM::SLLI, DL, VT, O), 0);
    };
    // 编译器零寄存器 r63（入口清零、永不变）：小常量直接一条 addi。
    if (Q == 0) {
      SDValue Zero = CurDAG->getRegister(RM::R63, VT);
      auto MkADDIz = [&](SDValue Base, int64_t imm) {
        SDValue O[] = {Base, TC(imm)};
        return SDValue(CurDAG->getMachineNode(RM::ADDI, DL, VT, O), 0);
      };
      SDValue Rd = Zero;
      int64_t Rem = R;
      while (Rem > 1023) { Rd = MkADDIz(Rd, 1023); Rem -= 1023; }
      while (Rem < -1024) { Rd = MkADDIz(Rd, -1024); Rem += 1024; }
      if (Rem || Rd == Zero)
        Rd = MkADDIz(Rd, Rem);
      return Rd;
    }
    if (Q >= -0x20000 && Q <= 0x1FFFF) {
      SDValue Rd = MkLU(Q);
      while (R > 1023) { Rd = MkADDI(Rd, 1023); R -= 1023; }
      while (R < -1024) { Rd = MkADDI(Rd, -1024); R += 1024; }
      if (R) Rd = MkADDI(Rd, R);
      return Rd;
    }
    // 3) 32 位形式（V 是某个 32 位值的符号/零扩展）
    {
      const int64_t V32 = (int64_t)(int32_t)(uint32_t)Bits;
      if (V32 == V) {
        // sext32：lu12i 的 sext 已经给出正确的高位，不需要额外指令。
        int64_t q = V32 >= 0 ? (V32 + 2048) / 4096 : (V32 + 2048) / 4096;
        int64_t r = V32 - q * 4096;
        if (q >= -0x20000 && q <= 0x1FFFF) {
          SDValue Rd = MkLU(q);
          while (r > 1023) { Rd = MkADDI(Rd, 1023); r -= 1023; }
          while (r < -1024) { Rd = MkADDI(Rd, -1024); r += 1024; }
          if (r) Rd = MkADDI(Rd, r);
          return Rd;
        }
      }
      const uint64_t Z32 = (uint64_t)(uint32_t)Bits;
      if ((int64_t)Z32 == V) {
        // zext32：按 32 位模式物化后清零高 32 位（slli+srlI）。
        int64_t q = (int64_t)(Z32 + 2048) / 4096;
        if (q >= 0 && q <= 0x1FFFF) {
          int64_t r = (int64_t)Z32 - q * 4096;
          if (q > 0) {
          SDValue Rd = MkLU(q);
          while (r > 1023) { Rd = MkADDI(Rd, 1023); r -= 1023; }
          while (r < -1024) { Rd = MkADDI(Rd, -1024); r += 1024; }
          if (r) Rd = MkADDI(Rd, r);
          // 高位清零
          SDValue A = SDValue(CurDAG->getMachineNode(
              RM::SLLI, DL, VT, {Rd, TC(32)}), 0);
          return SDValue(CurDAG->getMachineNode(
              RM::SRLI, DL, VT, {A, TC(32)}), 0);
          }
        }
      }
    }
    // 4) 移位因式分解：V = W << k
    if (Bits != 0) {
      unsigned K = (unsigned)__builtin_ctzll((unsigned long long)Bits);
      if (K > 0 && K < 64) {
        uint64_t W = Bits >> K;
        if ((W & 0xFFF) == 0 || W <= 0xFFFFFFFFull) {
          SDValue Wv = MaterializeConst(W, VT);
          if (Wv.getNode())
            return SDValue(CurDAG->getMachineNode(
                RM::SLLI, DL, VT, {Wv, TC((int64_t)K)}), 0);
        }
      }
    }
    SDValue Rd = MkLU(0);
    for (int i = 5; i >= 0; --i) {
      if (i != 5) Rd = MkSLLI(Rd, 12);
      int64_t g = (Bits >> (12 * i)) & 0xFFF;
      while (g > 1023) { Rd = MkADDI(Rd, 1023); g -= 1023; }
      if (g) Rd = MkADDI(Rd, g);
    }
    return Rd;
  };
  auto FpBin = [&](int Kind, MVT VT) -> unsigned {
    bool D = VT == MVT::f64, H = VT == MVT::f16, BF = VT == MVT::bf16;
    switch (Kind) {
    case 0: return D ? RM::FADD_D : H ? RM::FADD_H : BF ? RM::FADD_BF : RM::FADD_S;
    case 1: return D ? RM::FSUB_D : H ? RM::FSUB_H : BF ? RM::FSUB_BF : RM::FSUB_S;
    case 2: return D ? RM::FMUL_D : H ? RM::FMUL_H : BF ? RM::FMUL_BF : RM::FMUL_S;
    case 3: return D ? RM::FDIV_D : H ? RM::FDIV_H : BF ? RM::FDIV_BF : RM::FDIV_S;
    case 4: return D ? RM::FMIN_D : H ? RM::FMIN_H : BF ? RM::FMIN_BF : RM::FMIN_S;
    default: return D ? RM::FMAX_D : H ? RM::FMAX_H : BF ? RM::FMAX_BF : RM::FMAX_S;
    }
  };
  auto FpUn = [&](int Kind, MVT VT) -> unsigned {
    bool D = VT == MVT::f64, H = VT == MVT::f16, BF = VT == MVT::bf16;
    switch (Kind) {
    case 0: return D ? RM::FSQRT_D : H ? RM::FSQRT_H : BF ? RM::FSQRT_BF : RM::FSQRT_S;
    case 1: return D ? RM::FSGNJX_D : H ? RM::FSGNJX_H : BF ? RM::FSGNJX_BF : RM::FSGNJX_S;
    default: return D ? RM::FSGNJN_D : H ? RM::FSGNJN_H : BF ? RM::FSGNJN_BF : RM::FSGNJN_S;
    }
  };
  auto FpCmp = [&](int Kind, MVT VT) -> unsigned {
    bool D = VT == MVT::f64, H = VT == MVT::f16, BF = VT == MVT::bf16;
    switch (Kind) {
    case 0: return D ? RM::FEQ_D : H ? RM::FEQ_H : BF ? RM::FEQ_BF : RM::FEQ_S;
    case 1: return D ? RM::FLT_D : H ? RM::FLT_H : BF ? RM::FLT_BF : RM::FLT_S;
    default: return D ? RM::FLE_D : H ? RM::FLE_H : BF ? RM::FLE_BF : RM::FLE_S;
    }
  };
  auto FpExtOpc = [&](MVT Src, MVT Dst) -> unsigned {
    bool SH = Src == MVT::f16, SB = Src == MVT::bf16, SD = Src == MVT::f32;
    if (Dst == MVT::f64) return SH ? RM::FCVT_D_H : SB ? RM::FCVT_D_BF : RM::FCVT_D_S;
    return SH ? RM::FCVT_S_H : SB ? RM::FCVT_S_BF : 0;
  };
  auto FpRoundOpc = [&](MVT Src, MVT Dst) -> unsigned {
    bool DH = Dst == MVT::f16, DB = Dst == MVT::bf16;
    if (Src == MVT::f64) return DH ? RM::FCVT_H_D : DB ? RM::FCVT_BF_D : RM::FCVT_S_D;
    return DH ? RM::FCVT_H_S : DB ? RM::FCVT_BF_S : 0;
  };
  // 把 add(基址, 常量) 里的常量合并进访存立即数（出栈参数 store、结构体字段
  // 访问等常见形态）。注意 FoldBase 仍可能是 FrameIndex：-O2 的 DAG 会把
  // va_list 游标前向替换成保存区固定栈对象的地址，于是 va_arg 的
  // "load (add frameindex, 8*slot)" 正是这种形态。合并后由
  // MaterializeMemOperands 决定立即数里放帧索引还是常量。
  // 立即数域是 12 位有符号、按访问宽度缩放，所以可折进访存指令的字节范围是
  // [-2048*Size, 2047*Size]（不是固定的 ±2000；那是 1 字节访问的范围）。
  // Dhrystone Proc_8 的 "store (add ptr, 5000)" 是 4 字节访问：5000/4=1250
  // 完全装得下，但固定 ±2000 的旧判据把它留成了 lu12i+addi+add 三条指令。
  auto FoldMemAddress = [&](SDValue Base, int64_t NodeOff, unsigned Size,
                            SDValue &OutBase, int64_t &OutOff) {
    OutBase = Base;
    OutOff = NodeOff;
    if (Base.getOpcode() != ISD::ADD)
      return;
    SDValue L = Base.getOperand(0), R = Base.getOperand(1);
    int64_t Add;
    SDValue FoldBase;
    if (auto *C = dyn_cast<ConstantSDNode>(R)) {
      Add = C->getSExtValue();
      FoldBase = L;
    } else if (auto *C = dyn_cast<ConstantSDNode>(L)) {
      Add = C->getSExtValue();
      FoldBase = R;
    } else {
      return;
    }
    int64_t Total = NodeOff + Add;
    const int64_t Sz = (int64_t)std::max(1u, Size);
    if (Total % Sz != 0 || Total < -2048 * Sz || Total > 2047 * Sz)
      return;
    OutBase = FoldBase;
    OutOff = Total;
  };

  // 把 (基址, 常量偏移) 变成机器指令的 (基址寄存器, 立即数操作数)。
  // 访存指令只有一个立即数域（按访问宽度缩放），所以 FrameIndex 作为基址时
  // 只能二选一：
  //   * 偏移 0：立即数域放帧索引，基址用 r18（一条指令，PEI 消解帧索引）；
  //   * 偏移 != 0：先 "addi rt, r18, %frameindex" 物化出对象地址，再把常量
  //     放进立即数域（两条指令）。**不能丢掉偏移**——否则 -O2 的 va_list
  //     游标（被 DAG 前向替换成保存区 slot0 的帧索引）会让后面的 va_arg
  //     全部读回 slot0。
  //   偏移超出立即数范围 / 不是访问宽度的整数倍时，退化为物化常量 + add。
  auto MaterializeMemOperands = [&](SDValue Base, int64_t ImmOff, unsigned Size,
                                    SDValue &OutBase, SDValue &OutOff) {
    SDValue Zero = CurDAG->getTargetConstant(0, DL, MVT::i64);
    SDValue R18 = CurDAG->getRegister(RM::R18, MVT::i64);
    const int64_t Sz = (int64_t)std::max(1u, Size);
    auto FitsImm = [&](int64_t Off) {
      // 立即数域是符号 12 位、按访问宽度缩放。
      return Off % Sz == 0 && Off >= -2048 * Sz && Off <= 2047 * Sz;
    };
    auto MaterializeAdd = [&](SDValue B, int64_t Off) -> SDValue {
      return SDValue(CurDAG->getMachineNode(
                         RM::ADD, DL, MVT::i64,
                         {B, MaterializeConst((uint64_t)Off, MVT::i64)}), 0);
    };
    OutOff = Zero;
    if (Base.getOpcode() != ISD::FrameIndex) {
      if (ImmOff && !FitsImm(ImmOff))
        Base = MaterializeAdd(Base, ImmOff);
      else
        OutOff = CurDAG->getTargetConstant(ImmOff, DL, MVT::i64);
      OutBase = Base;
      return;
    }
    int FI = cast<FrameIndexSDNode>(Base)->getIndex();
    SDValue FIIdx = CurDAG->getTargetFrameIndex(FI, MVT::i64);
    if (ImmOff == 0) {
      OutBase = R18;
      OutOff = FIIdx;
      return;
    }
    // 对象地址 = r18 + 帧索引（PEI 之后再消解成 addi rt, r18, <offset>）。
    SDValue FIAddr = SDValue(CurDAG->getMachineNode(RM::ADDI, DL, MVT::i64,
                                                   {R18, FIIdx}), 0);
    if (FitsImm(ImmOff)) {
      OutBase = FIAddr;
      OutOff = CurDAG->getTargetConstant(ImmOff, DL, MVT::i64);
      return;
    }
    OutBase = MaterializeAdd(FIAddr, ImmOff);
    OutOff = Zero;
  };

  switch (N->getOpcode()) {
  // i32 合法之后 i32<->i64 的显式扩展会留在 DAG 里：
  //  * sign_extend / any_extend i32->i64：寄存器里本来就是符号扩展形态，
  //    零指令（直接换成操作数）；
  //  * zero_extend i32->i64：slli 32 + srli 32 清零高 32 位。
  case ISD::SIGN_EXTEND: case ISD::ANY_EXTEND: {
    MVT SrcVT = N->getOperand(0).getSimpleValueType();
    MVT DstVT = N->getSimpleValueType(0);
    if (DstVT != MVT::i64 || SrcVT != MVT::i32)
      Fail("integer extend shape");
    ReplaceNode(N, N->getOperand(0).getNode());
    return;
  }
  case ISD::ZERO_EXTEND: {
    MVT SrcVT = N->getOperand(0).getSimpleValueType();
    MVT DstVT = N->getSimpleValueType(0);
    if (DstVT != MVT::i64 || SrcVT != MVT::i32)
      Fail("zero extend shape");
    // 源已知零扩展到 32 位以内（高 32 位本来就是 0）时 zext 是恒等：寄存器
    // 里已经是零扩展形态。CoreMark crc16 的 (zext (and x,255)) 就属于这种。
    if (rmIsKnownZeroExtended(N->getOperand(0), 32)) {
      ReplaceNode(N, N->getOperand(0).getNode());
      return;
    }
    SDValue Sh = CurDAG->getTargetConstant(32, DL, MVT::i64);
    SDValue Ops[] = {N->getOperand(0), Sh};
    SDValue L =
        SDValue(CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64, Ops), 0);
    SDValue Ops2[] = {L, Sh};
    ReplaceNode(N, CurDAG->getMachineNode(RM::SRLI, DL, MVT::i64, Ops2));
    return;
  }
  case ISD::Constant: {
    auto *C = cast<ConstantSDNode>(N);
    SDValue Rd = MaterializeConst((uint64_t)C->getSExtValue(),
                                  N->getSimpleValueType(0));
    ReplaceNode(N, Rd.getNode());
    return;
  }
  case ISD::BITCAST: {
    MVT SrcVT = N->getOperand(0).getSimpleValueType();
    MVT DstVT = N->getSimpleValueType(0);
    bool SameWidth = (SrcVT == MVT::i64 && DstVT == MVT::f64) ||
                     (SrcVT == MVT::f64 && DstVT == MVT::i64) ||
                     (SrcVT == MVT::i32 && DstVT == MVT::f32) ||
                     (SrcVT == MVT::f32 && DstVT == MVT::i32);
    if (!SameWidth)
      break;
    SDValue Ops[] = {N->getOperand(0)};
    SDValue Mv = SDValue(CurDAG->getMachineNode(RM::MV, DL, DstVT, Ops), 0);
    // f32 值的高 32 位是 FP 指令清零的；bitcast 成 i32 后要恢复
    // "高 32 位 = bit31" 的符号扩展形态（addiw 一条）。
    if (SrcVT == MVT::f32 && DstVT == MVT::i32) {
      SDValue Z = CurDAG->getTargetConstant(0, DL, MVT::i64);
      SDValue Ops2[] = {Mv, Z};
      ReplaceNode(N, CurDAG->getMachineNode(RM::ADDIW, DL, MVT::i32, Ops2));
      return;
    }
    ReplaceNode(N, Mv.getNode());
    return;
  }
  case ISD::ConstantFP: {
    auto *C = cast<ConstantFPSDNode>(N);
    APInt Bits = C->getValueAPF().bitcastToAPInt();
    SDValue Rd = MaterializeConst((uint64_t)Bits.getZExtValue(),
                                  N->getSimpleValueType(0));
    ReplaceNode(N, Rd.getNode());
    return;
  }
  case ISD::FADD: case ISD::FSUB: case ISD::FMUL: case ISD::FDIV:
  case ISD::FMINNUM: case ISD::FMAXNUM: {
    MVT VT = N->getSimpleValueType(0);
    int Kind;
    switch (N->getOpcode()) {
    case ISD::FADD: Kind = 0; break;
    case ISD::FSUB: Kind = 1; break;
    case ISD::FMUL: Kind = 2; break;
    case ISD::FDIV: Kind = 3; break;
    case ISD::FMINNUM: Kind = 4; break;
    default: Kind = 5; break;
    }
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1)};
    ReplaceNode(N, CurDAG->getMachineNode(FpBin(Kind, VT), DL, VT, Ops));
    return;
  }
  case ISD::FMA:
  case ISD::FMULADD: {
    // a*b + c；ISA 的 fmadd 是两地址累加，加数 c 与结果共用寄存器（Constraints）。
    MVT VT = N->getSimpleValueType(0);
    unsigned Opc = VT == MVT::f32 ? RM::FMADD_CG_S
                   : VT == MVT::f16 ? RM::FMADD_CG_H
                   : VT == MVT::bf16 ? RM::FMADD_CG_BF
                                     : RM::FMADD_CG_D;
    SDValue Ops[] = {N->getOperand(2), N->getOperand(0), N->getOperand(1)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, VT, Ops));
    return;
  }
  case ISD::FSQRT: {
    MVT VT = N->getSimpleValueType(0);
    SDValue Ops[] = {N->getOperand(0)};
    ReplaceNode(N, CurDAG->getMachineNode(FpUn(0, VT), DL, VT, Ops));
    return;
  }
  case ISD::FCOPYSIGN: {
    // copysign(a,b) = fsgnj(b, a)：RM 的 fsgnj 约定是
    //   rd = { 符号(rs1), 尾数(rs2) }
    // （见 RM-Tools/sim/sim.cpp 与 spike-rm 的 fsgnj 实现），
    // 所以符号源 b 放 rs1、数值源 a 放 rs2。
    MVT VT = N->getSimpleValueType(0);
    SDValue Rs1 = N->getOperand(1), Rs2 = N->getOperand(0);
    bool D = VT == MVT::f64, H = VT == MVT::f16, BF = VT == MVT::bf16;
    unsigned Opc = D ? RM::FSGNJ_D : H ? RM::FSGNJ_H : BF ? RM::FSGNJ_BF : RM::FSGNJ_S;
    SDValue Ops[] = {Rs1, Rs2};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, VT, Ops));
    return;
  }
  // 位操作一元/二元指令：ISA 有 clz/ctz/cpop/rev8/rev16/bset/bclr/bext，
  // 直接映射，避免 legalizer 展开成一长串位运算。
  case ISD::CTLZ: case ISD::CTTZ: case ISD::CTPOP: {
    MVT VT = N->getSimpleValueType(0);
    unsigned Opc = N->getOpcode();
    unsigned MOpc = Opc == ISD::CTLZ ? RM::CLZ
                   : Opc == ISD::CTTZ ? RM::CTZ : RM::CPOP;
    if (VT == MVT::i32) {
      // ISA 只有 64 位 clz/ctz/cpop。
      //  * cttz：符号扩展形态的低 32 位就是值本身，ctz64 == cttz32（x != 0）；
      //  * ctlz：clz64(x << 32) == clz32(x)；
      //  * cpop：先零扩展到 64 位再 cpop。
      SDValue Sh32 = CurDAG->getTargetConstant(32, DL, MVT::i64);
      SDValue Src = N->getOperand(0);
      if (Opc == ISD::CTTZ) {
        SDValue Ops[] = {Src};
        ReplaceNode(N, CurDAG->getMachineNode(RM::CTZ, DL, VT, Ops));
        return;
      }
      SDValue Ops[] = {Src, Sh32};
      SDValue Wide =
          SDValue(CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64, Ops), 0);
      if (Opc == ISD::CTLZ) {
        SDValue Ops2[] = {Wide};
        ReplaceNode(N, CurDAG->getMachineNode(RM::CLZ, DL, VT, Ops2));
        return;
      }
      SDValue Ops2[] = {Wide, Sh32};
      SDValue Z = SDValue(
          CurDAG->getMachineNode(RM::SRLI, DL, MVT::i64, Ops2), 0);
      SDValue Ops3[] = {Z};
      ReplaceNode(N, CurDAG->getMachineNode(RM::CPOP, DL, VT, Ops3));
      return;
    }
    if (VT != MVT::i64)
      Fail("bit count type");
    SDValue Ops[] = {N->getOperand(0)};
    ReplaceNode(N, CurDAG->getMachineNode(MOpc, DL, MVT::i64, Ops));
    return;
  }
  case ISD::FABS: case ISD::FNEG: {
    MVT VT = N->getSimpleValueType(0);
    unsigned Opc = FpUn(N->getOpcode() == ISD::FABS ? 1 : 2, VT);
    SDValue R = N->getOperand(0);
    SDValue Ops[] = {R, R};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, VT, Ops));
    return;
  }
  case ISD::SINT_TO_FP: case ISD::UINT_TO_FP: {
    MVT DstVT = N->getSimpleValueType(0);
    MVT SrcVT = N->getOperand(0).getSimpleValueType();
    bool Sgn = N->getOpcode() == ISD::SINT_TO_FP;
    // i32 源：直接 fcvt.s/d.w(u)（取低 32 位按有/无符号转换），
    // 省掉原先"先扩成 i64 再 fcvt.l"的移位对。
    if (SrcVT == MVT::i32) {
      unsigned WOpc = DstVT == MVT::f64 ? (Sgn ? RM::FCVT_D_W : RM::FCVT_D_WU)
                                        : (Sgn ? RM::FCVT_S_W : RM::FCVT_S_WU);
      SDValue Ops[] = {N->getOperand(0)};
      ReplaceNode(N, CurDAG->getMachineNode(WOpc, DL, DstVT, Ops));
      return;
    }
    unsigned Opc = DstVT == MVT::f64 ? (Sgn ? RM::FCVT_D_L : RM::FCVT_D_LU)
                                     : (Sgn ? RM::FCVT_S_L : RM::FCVT_S_LU);
    SDValue Ops[] = {N->getOperand(0)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, DstVT, Ops));
    return;
  }
  case ISD::FP_TO_SINT: case ISD::FP_TO_UINT: {
    MVT ResVT = N->getSimpleValueType(0);
    MVT SrcVT = N->getOperand(0).getSimpleValueType();
    bool Sgn = N->getOpcode() == ISD::FP_TO_SINT;
    if (ResVT == MVT::i32) {
      // fcvt.w.* / fcvt.wu.* 直接给出 32 位结果并符号扩展到 64 位
      // （ISA 手册 §2.4：带 w 后缀的结果按 32 位符号扩展），
      // 正好是 i32 的规范形态，一条指令即可。
      unsigned WOpc = SrcVT == MVT::f64 ? (Sgn ? RM::FCVT_W_D : RM::FCVT_WU_D)
                                        : (Sgn ? RM::FCVT_W_S : RM::FCVT_WU_S);
      SDValue Ops[] = {N->getOperand(0)};
      ReplaceNode(N, CurDAG->getMachineNode(WOpc, DL, MVT::i32, Ops));
      return;
    }
    unsigned Opc = SrcVT == MVT::f64 ? (Sgn ? RM::FCVT_L_D : RM::FCVT_LU_D)
                                     : (Sgn ? RM::FCVT_L_S : RM::FCVT_LU_S);
    SDValue Ops[] = {N->getOperand(0)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::i64, Ops));
    return;
  }
  case ISD::FP_EXTEND: {
    MVT Src = N->getOperand(0).getSimpleValueType();
    MVT Dst = N->getSimpleValueType(0);
    unsigned Opc = FpExtOpc(Src, Dst);
    if (!Opc) break;
    SDValue Ops[] = {N->getOperand(0)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, Dst, Ops));
    return;
  }
  case ISD::FP_ROUND: {
    MVT Src = N->getOperand(0).getSimpleValueType();
    MVT Dst = N->getSimpleValueType(0);
    unsigned Opc = FpRoundOpc(Src, Dst);
    if (!Opc) break;
    SDValue Ops[] = {N->getOperand(0)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, Dst, Ops));
    return;
  }
  case ISD::SETCC: {
    MVT VT = N->getOperand(0).getSimpleValueType();
    if (!VT.isFloatingPoint()) {
      // 整数比较 -> 0/1：slt/sltu 直接给出；等于/不等用 xor + seqz/snez；
      // 大于/大于等于交换操作数；小于等于/大于等于再取反（seqz）。
      ISD::CondCode CC = cast<CondCodeSDNode>(N->getOperand(2))->get();
      SDValue A = N->getOperand(0), B = N->getOperand(1);
      unsigned CmpOpc = 0;
      bool Swap = false, Invert = false;
      switch (CC) {
      case ISD::SETEQ: case ISD::SETUEQ: CmpOpc = 0; break;  // xor + seqz
      case ISD::SETNE: case ISD::SETUNE: CmpOpc = 1; break;  // xor + snez
      case ISD::SETLT: CmpOpc = RM::SLT; break;
      case ISD::SETGT: CmpOpc = RM::SLT; Swap = true; break;
      case ISD::SETLE: CmpOpc = RM::SLT; Swap = true; Invert = true; break;
      case ISD::SETGE: CmpOpc = RM::SLT; Invert = true; break;
      case ISD::SETULT: CmpOpc = RM::SLTU; break;
      case ISD::SETUGT: CmpOpc = RM::SLTU; Swap = true; break;
      case ISD::SETULE: CmpOpc = RM::SLTU; Swap = true; Invert = true; break;
      case ISD::SETUGE: CmpOpc = RM::SLTU; Invert = true; break;
      default: Fail("integer SETCC cond");
      }
      SDValue L = Swap ? B : A, R = Swap ? A : B;
      SDValue Cmp;
      if (CmpOpc == 0 || CmpOpc == 1) {
        // 与零比较（x == 0 / x != 0）：直接用 SEQZ/SNEZ，省掉 xor。
        // 这是 C 里最常见的比较形态（if (p)、if (!x) 等）。
        auto *CL = dyn_cast<ConstantSDNode>(L);
        auto *CR = dyn_cast<ConstantSDNode>(R);
        SDValue X;
        if (CL && CL->isZero())
          X = R;
        else if (CR && CR->isZero())
          X = L;
        else
          X = SDValue(CurDAG->getMachineNode(RM::XOR, DL, MVT::i64, {L, R}), 0);
        unsigned Opc = CmpOpc == 0 ? RM::SEQZ : RM::SNEZ;
        Cmp = SDValue(CurDAG->getMachineNode(Opc, DL, MVT::i64, {X}), 0);
      } else if (auto *CR = dyn_cast<ConstantSDNode>(R)) {
        // 与常量比较：slti/sltiu 一条指令完成（省掉常量物化）。
        //  * 有符号：立即数 [-1024,1023] 符号扩展后与 64 位值比较正确；
        //  * i64 无符号：同一范围（立即数非负）也是正确的 64 位无符号比较；
        //  * i32 无符号：符号扩展形态里负值映射到巨大无符号数，sltiu 对
        //    非负立即数 [0,1023] 同样正确（f(u)=sext32(u) 保持 u32 的序）。
        int64_t Imm = CR->getSExtValue();
        if (CmpOpc == RM::SLT && Imm >= -1024 && Imm <= 1023)
          Cmp = SDValue(CurDAG->getMachineNode(RM::SLTI, DL, MVT::i64,
                                               {L, CurDAG->getTargetConstant(
                                                       Imm, DL, MVT::i64)}),
                        0);
        else if (CmpOpc == RM::SLTU && Imm >= 0 && Imm <= 1023)
          Cmp = SDValue(CurDAG->getMachineNode(RM::SLTIU, DL, MVT::i64,
                                               {L, CurDAG->getTargetConstant(
                                                       Imm, DL, MVT::i64)}),
                        0);
      }
      if (!Cmp)
        Cmp = SDValue(CurDAG->getMachineNode(CmpOpc, DL, MVT::i64, {L, R}), 0);
      if (Invert)
        Cmp = SDValue(CurDAG->getMachineNode(RM::SEQZ, DL, MVT::i64, {Cmp}), 0);
      ReplaceNode(N, Cmp.getNode());
      return;
    }
    ISD::CondCode CC = cast<CondCodeSDNode>(N->getOperand(2))->get();
    SDValue A = N->getOperand(0), B = N->getOperand(1);
    unsigned Opc;
    bool Swap = false, Invert = false;
    switch (CC) {
    case ISD::SETEQ: case ISD::SETOEQ: Opc = FpCmp(0, VT); break;
    case ISD::SETNE: case ISD::SETONE: Opc = FpCmp(0, VT); Invert = true; break;
    case ISD::SETLT: case ISD::SETOLT: Opc = FpCmp(1, VT); break;
    case ISD::SETLE: case ISD::SETOLE: Opc = FpCmp(2, VT); break;
    case ISD::SETGT: case ISD::SETOGT: Opc = FpCmp(1, VT); Swap = true; break;
    case ISD::SETGE: case ISD::SETOGE: Opc = FpCmp(2, VT); Swap = true; break;
    // 无序比较：C 默认语义下 NaN 走 false 分支，用有序比较取反实现。
    case ISD::SETULT: Opc = FpCmp(2, VT); Swap = true; Invert = true; break;
    case ISD::SETULE: Opc = FpCmp(1, VT); Swap = true; Invert = true; break;
    case ISD::SETUGT: Opc = FpCmp(2, VT); Swap = true; break;
    case ISD::SETUGE: Opc = FpCmp(1, VT); Swap = true; break;
    case ISD::SETUNE: Opc = FpCmp(0, VT); Invert = true; break;
    // 有序/无序（NaN 判定）。RM 的 FP 比较只有 feq/flt/fle，且三者遇 NaN 全返假，
    // 所以 feq(x, x) 恰好就是"x 不是 NaN"：
    //   seto(a,b)  = !isnan(a) && !isnan(b) =  feq(a,a) &  feq(b,b)
    //   setuo(a,b) =  isnan(a) ||  isnan(b) = ~feq(a,a) | ~feq(b,b)
    // C 的 isnan()/isunordered() 会生成这两个条件码；musl 的 math 里有。
    case ISD::SETO:
    case ISD::SETUO: {
      const unsigned Feq = FpCmp(0, VT);
      auto SelfEq = [&](SDValue X) {
        return SDValue(CurDAG->getMachineNode(Feq, DL, MVT::i64, {X, X}), 0);
      };
      SDValue EqA = SelfEq(A), EqB = SelfEq(B);
      SDValue One = CurDAG->getTargetConstant(1, DL, MVT::i64);
      if (CC == ISD::SETO) {
        ReplaceNode(N, CurDAG->getMachineNode(RM::AND, DL, MVT::i64, {EqA, EqB}));
        return;
      }
      SDValue NA = SDValue(
          CurDAG->getMachineNode(RM::XORI, DL, MVT::i64, {EqA, One}), 0);
      SDValue NB = SDValue(
          CurDAG->getMachineNode(RM::XORI, DL, MVT::i64, {EqB, One}), 0);
      ReplaceNode(N, CurDAG->getMachineNode(RM::OR, DL, MVT::i64, {NA, NB}));
      return;
    }
    default: Fail("unsupported FP setcc");
    }
    SDValue L = Swap ? B : A, R2 = Swap ? A : B;
    SDValue Cmp = SDValue(CurDAG->getMachineNode(Opc, DL, MVT::i64,
                                                 {L, R2}), 0);
    if (!Invert) { ReplaceNode(N, Cmp.getNode()); return; }
    SDValue Ops[] = {Cmp, CurDAG->getTargetConstant(1, DL, MVT::i64)};
    ReplaceNode(N, CurDAG->getMachineNode(RM::XORI, DL, MVT::i64, Ops));
    return;
  }
  // 取局部变量地址：FrameIndex 作为值出现 -> ADDI rd, R18, targetframeindex
  case ISD::TargetFrameIndex:
    // TargetFrameIndex 不是可执行指令：它只作为机器指令的 frameindex 操作数
    // 存在（InstrEmitter 会把它变成 MO_FrameIndex，PEI 再消除）。不要试图
    // 再读它的操作数（该类节点 0 个操作数，索引存在节点自身）。
    N->setNodeId(-1);
    return;
  case ISD::FrameIndex: {
    int FI = cast<FrameIndexSDNode>(N)->getIndex();
    SDValue Base = CurDAG->getRegister(RM::R18, MVT::i64);
    SDValue Ops[] = {Base, CurDAG->getTargetFrameIndex(FI, MVT::i64)};
    ReplaceNode(N, CurDAG->getMachineNode(RM::ADDI, DL, MVT::i64, Ops));
    return;
  }
  // 除法/取余：i64 用 div/divu/rem/remu，i32 用 divw/divuw/remw/remuw。
  case ISD::SDIV: case ISD::UDIV: case ISD::SREM: case ISD::UREM: {
    MVT VT = N->getSimpleValueType(0);
    const bool Is32 = (VT == MVT::i32);
    unsigned Opc;
    switch (N->getOpcode()) {
    case ISD::SDIV: Opc = Is32 ? RM::DIVW : RM::DIV; break;
    case ISD::UDIV: Opc = Is32 ? RM::DIVUW : RM::DIVU; break;
    case ISD::SREM: Opc = Is32 ? RM::REMW : RM::REM; break;
    default: Opc = Is32 ? RM::REMUW : RM::REMU; break;
    }
    // divuw/remuw 与其它 W 指令一样把 32 位结果符号扩展（手册 §2.4），
    // 结果已经是 i32 的规范形态，不需要再补 addiw。
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, VT, Ops));
    return;
  }
  // 窄类型扩展（C 前端会给 i8/i16/i32 参数加 signext/zeroext 属性）：
  // i8/i16 提升到 i32，扩展 = sext.b/sext.h（写好低 8/16 位即满足符号扩展形态）。
  case ISD::SIGN_EXTEND_INREG: {
    MVT ResVT = N->getSimpleValueType(0);
    auto *VTSD = dyn_cast<VTSDNode>(N->getOperand(1));
    if (!VTSD)
      Fail("SIGN_EXTEND_INREG shape");
    unsigned Bits = VTSD->getVT().getSizeInBits();
    SDValue Src = N->getOperand(0);
    if (ResVT == MVT::i32) {
      if (Bits == 8) {
        ReplaceNode(N, CurDAG->getMachineNode(RM::SEXT_B, DL, MVT::i32, Src));
        return;
      }
      if (Bits == 16) {
        ReplaceNode(N, CurDAG->getMachineNode(RM::SEXT_H, DL, MVT::i32, Src));
        return;
      }
      Fail("SIGN_EXTEND_INREG i32 bits");
    }
    if (ResVT != MVT::i64)
      Fail("SIGN_EXTEND_INREG shape");
    if (Bits >= 64)
      Fail("SIGN_EXTEND_INREG bits");
    // i8/i16 有单指令扩展；i32 的 sext.w 就是 addiw rd, rs, 0。
    if (Bits == 32) {
      // i32 的 sext.w 就是 addiw rd, rs, 0。
      // 更进一步：若源是 W 形式可覆盖的 64 位二元运算且只被这里使用，直接选
      // W 指令——addw/subw/mulw/sllw/srlw/sraw/divw/remw 的语义正是
      // "算 32 位并把 bit31 符号扩展"，于是整条扩展指令都省掉。
      // 注意：此时源节点尚未被选择（反向拓扑序），取它的两个操作数即可。
      SDNode *SrcN = Src.getNode();
      unsigned WOpc = 0;
      switch (SrcN->getOpcode()) {
      case ISD::ADD:  WOpc = RM::ADDW;  break;
      case ISD::SUB:  WOpc = RM::SUBW;  break;
      case ISD::MUL:  WOpc = RM::MULW;  break;
      case ISD::SHL:  WOpc = RM::SLLW;  break;
      case ISD::SRL:  WOpc = RM::SRLW;  break;
      case ISD::SRA:  WOpc = RM::SRAW;  break;
      case ISD::SDIV: WOpc = RM::DIVW;  break;
      case ISD::UDIV: WOpc = RM::DIVUW; break;
      case ISD::SREM: WOpc = RM::REMW;  break;
      case ISD::UREM: WOpc = RM::REMUW; break;
      default: break;
      }
      if (WOpc && SrcN->hasOneUse() && SrcN->getNumOperands() == 2) {
        auto Z = [&](SDValue V) -> SDValue {
          auto *C = dyn_cast<ConstantSDNode>(V);
          return (C && C->isZero()) ? CurDAG->getRegister(RM::R63, MVT::i64) : V;
        };
        SDValue Ops[] = {Z(SrcN->getOperand(0)), Z(SrcN->getOperand(1))};
        ReplaceNode(N, CurDAG->getMachineNode(WOpc, DL, MVT::i64, Ops));
        return;
      }
      SDValue Z = CurDAG->getTargetConstant(0, DL, MVT::i64);
      SDValue Ops[] = {Src, Z};
      ReplaceNode(N, CurDAG->getMachineNode(RM::ADDIW, DL, MVT::i64, Ops));
      return;
    }
    if (Bits == 8) {
      ReplaceNode(N, CurDAG->getMachineNode(RM::SEXT_B, DL, MVT::i64, Src));
      return;
    }
    if (Bits == 16) {
      ReplaceNode(N, CurDAG->getMachineNode(RM::SEXT_H, DL, MVT::i64, Src));
      return;
    }
    unsigned Sh = 64 - Bits;
    bool Signed = true;
    SDValue ShAmt = CurDAG->getTargetConstant(Sh, DL, MVT::i64);
    SDValue S1[] = {Src, ShAmt};
    SDValue Shifted =
        SDValue(CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64, S1), 0);
    SDValue S2[] = {Shifted, CurDAG->getTargetConstant(Sh, DL, MVT::i64)};
    ReplaceNode(N, CurDAG->getMachineNode(
                       Signed ? RM::SRAI : RM::SRLI, DL, MVT::i64, S2));
    return;
  }
  // 显式截断（C 的 (int) 转换）：i64 -> i32 用 addiw（sext.w）一条指令，
  // 结果天然是符号扩展形态。更窄的目标类型（i8/i16）已由类型合法化提升到 i32。
  case ISD::TRUNCATE: {
    MVT ResVT = N->getSimpleValueType(0);
    if (ResVT != MVT::i32)
      Fail("TRUNCATE result type");
    SDValue Z = CurDAG->getTargetConstant(0, DL, MVT::i64);
    SDValue Ops[] = {N->getOperand(0), Z};
    ReplaceNode(N, CurDAG->getMachineNode(RM::ADDIW, DL, MVT::i32, Ops));
    return;
  }
  // 乘法高位（常数除法的强度削减会用到）：mulhu/mulh
  case ISD::ROTL: case ISD::ROTR: {
    unsigned Opc = N->getOpcode() == ISD::ROTL ? RM::ROL : RM::ROR;
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::i64, Ops));
    return;
  }
  case ISD::MULHU: case ISD::MULHS: {
    unsigned Opc = N->getOpcode() == ISD::MULHU ? RM::MULHU : RM::MULH;
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::i64, Ops));
    return;
  }
  case ISD::ADD: case ISD::SUB: case ISD::AND: case ISD::OR: case ISD::XOR:
  case ISD::MUL: case ISD::SHL: case ISD::SRA: case ISD::SRL: {
    MVT VT = N->getSimpleValueType(0);
    const bool Is32 = (VT == MVT::i32);
    const unsigned OpcN = N->getOpcode();
    // 优化：AND x, (1<<N)-1 是零扩展低 N 位（i8/i16 的 zext 被 legalizer
    // 展开成这种掩码）。用 SLLI+SRLI 两条移位实现，避免为 0xFFFFFFFF 这类
    // 掩码物化一长串指令。i32 只在 N < 32 时成立（结果 bit31=0，零扩展与
    // 符号扩展形态一致）；更高的掩码直接走 64 位 and。
    if (OpcN == ISD::AND) {
      SDValue L = N->getOperand(0), R = N->getOperand(1);
      auto *C = dyn_cast<ConstantSDNode>(R);
      if (!C) {
        if ((C = dyn_cast<ConstantSDNode>(L)))
          std::swap(L, R);
      }
      if (C) {
        uint64_t M = C->getZExtValue();
        // 融合 (and (srl (shl X, 32), 32+C), M) -> (srl X, C) & M。
        // i32 的 lshr 被合法化成 ((X<<32)>>(32+C)) 的 64 位移位对；只要掩码 M
        // 的最高位低于 32-C，64 位逻辑右移从 X 高位（符号位）带进来的位一定
        // 落在掩码之外，可以直接对原始 64 位值右移。CoreMark matrix_test 的
        // bit_extract 就是这种形状，每条从 4 条指令降到 2 条。
        // 融合 (and (srl X, C), M) -> ((srl64 X, C) & M)。
        // 后端把 i32 值以"64 位符号扩展形态"存放，i32 的 lshr 被选择器展开成
        // (X<<32)>>(32+C) 两条（零扩展后再右移）。只要掩码 M 的最高位低于
        // 32-C，64 位逻辑右移从 X 高位（符号位）带进来的那些位一定落在掩码之外，
        // 所以可以直接对 X 右移 C 再与 M —— 2 条指令，比 3~4 条便宜。
        // 这也自动覆盖了 DAG 里已经是移位对形态（SRL(SHL(X,32),32+C)）的情况。
        auto GetShiftConst = [](SDValue V, uint64_t &Out) -> bool {
          if (auto *C = dyn_cast<ConstantSDNode>(V.getNode())) {
            Out = C->getZExtValue();
            return true;
          }
          return false;
        };
        {
          SDValue X;
          uint64_t C = 0;
          bool Matched = false;
          if (L.getOpcode() == ISD::SRL && L.getNumOperands() == 2 &&
              GetShiftConst(L.getOperand(1), C)) {
            X = L.getOperand(0);
            // 若 DAG 已经是 (X<<32)>>(32+C) 的移位对，剥掉内层左移。
            if (C >= 33 && C <= 63 && X.getOpcode() == ISD::SHL &&
                X.getNumOperands() == 2) {
              uint64_t Sh = 0;
              if (GetShiftConst(X.getOperand(1), Sh) && Sh == 32) {
                X = X.getOperand(0);
                C -= 32;
              }
            }
            Matched = (C >= 1 && C <= 31);
          }
          unsigned Mbits = M ? (64 - llvm::countl_zero(M)) : 0;
          // ANDI 的立即数是 11 位有符号（装得下 0..1023）；更大的掩码留给下面
          // 的通用路径处理，别在这里物化常量。
          if (Matched && C >= 1 && C <= 31 && M != 0 && M <= 1023 &&
              Mbits + C <= 32) {
            SDValue ShC = CurDAG->getTargetConstant(C, DL, MVT::i64);
            SDValue S = SDValue(
                CurDAG->getMachineNode(RM::SRLI, DL, MVT::i64, {X, ShC}), 0);
            if (M == 255) {
              ReplaceNode(N, CurDAG->getMachineNode(RM::ZEXT_B, DL, VT, S));
              return;
            }
            SDValue Mv = CurDAG->getTargetConstant(M, DL, MVT::i64);
            ReplaceNode(N,
                        CurDAG->getMachineNode(RM::ANDI, DL, VT, {S, Mv}));
            return;
          }
        }
        if (M != 0 && M != ~0ULL && (M & (M + 1)) == 0) {
          unsigned Nbits = 64 - llvm::countl_zero(M);
          if (Nbits >= 1 && Nbits < 64 && (!Is32 || Nbits < 32)) {
            if (Nbits == 8) {
              ReplaceNode(
                  N, CurDAG->getMachineNode(RM::ZEXT_B, DL, VT, L));
              return;
            }
            if (Nbits == 16) {
              ReplaceNode(
                  N, CurDAG->getMachineNode(RM::ZEXT_H, DL, VT, L));
              return;
            }
            // 立即数装得下的掩码（<= 1023）直接用一条 ANDI，比 slli+srli 少一条。
            // 只有大掩码（例如 0xFFFFFFFF / 0x3FFFFFFF）才值得用移位对实现。
            if (M > 1023) {
              unsigned Sh = 64 - Nbits;
              SDValue Shamt = CurDAG->getTargetConstant(Sh, DL, MVT::i64);
              SDValue T = SDValue(
                  CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64, {L, Shamt}), 0);
              SDValue Z = SDValue(
                  CurDAG->getMachineNode(RM::SRLI, DL, VT, {T, Shamt}), 0);
              ReplaceNode(N, Z.getNode());
              return;
            }
          }
        }
      }
    }
    // 用零寄存器 r63 代替常量 0 操作数：省掉专门的零物化指令
    // （例如 0 - x 直接变成 sub rd, r63, x，而不是先 li 一个 0）。
    auto SubstituteZeroReg = [&](SDValue V) -> SDValue {
      auto *C = dyn_cast<ConstantSDNode>(V);
      if (C && C->isZero())
        return CurDAG->getRegister(RM::R63, VT);
      return V;
    };
    SDValue Op0 = SubstituteZeroReg(N->getOperand(0));
    SDValue Op1 = SubstituteZeroReg(N->getOperand(1));
    // 常量折叠成立即数形式（addi/addiw/andi/ori/xori），省掉常量物化。
    // 操作数是符号扩展形态的 i32 值时，andi/ori/xori 的符号扩展立即数
    // 仍然保持"结果高 32 位 = bit31"的不变量（逐位论证见 docs）。
    if (OpcN == ISD::ADD || OpcN == ISD::SUB || OpcN == ISD::AND ||
        OpcN == ISD::OR || OpcN == ISD::XOR) {
      auto *C1 = dyn_cast<ConstantSDNode>(N->getOperand(1));
      auto *C0 = dyn_cast<ConstantSDNode>(N->getOperand(0));
      SDValue Other;
      int64_t Imm = 0;
      bool HaveImm = false;
      if (C1) {
        Other = N->getOperand(0);
        Imm = C1->getSExtValue();
        HaveImm = true;
        if (OpcN == ISD::SUB)
          Imm = -Imm;
      } else if (C0 && OpcN != ISD::SUB) {
        Other = N->getOperand(1);
        Imm = C0->getSExtValue();
        HaveImm = true;
      }
      if (HaveImm && Imm >= -1024 && Imm <= 1023) {
        unsigned IOp = 0;
        switch (OpcN) {
        case ISD::ADD: IOp = Is32 ? RM::ADDIW : RM::ADDI; break;
        case ISD::SUB: IOp = Is32 ? RM::ADDIW : RM::ADDI; break;
        case ISD::AND: IOp = RM::ANDI; break;
        case ISD::OR:  IOp = RM::ORI; break;
        default:       IOp = RM::XORI; break;
        }
        SDValue Ops[] = {Other, CurDAG->getTargetConstant(Imm, DL, MVT::i64)};
        ReplaceNode(N, CurDAG->getMachineNode(IOp, DL, VT, Ops));
        return;
      }
    }
    // 移位量是常量时用立即数移位，不要先物化一个寄存器再用寄存器版移位。
    // i64 移位语义按 63 取模，i32 按 31 取模，与 ISA 的 SLLI/SRLI/SRAI 一致。
    if (OpcN == ISD::SHL || OpcN == ISD::SRL || OpcN == ISD::SRA) {
      if (auto *C = dyn_cast<ConstantSDNode>(N->getOperand(1))) {
        if (!Is32) {
          uint64_t Amt = C->getZExtValue() & 63;
          if (Amt == 0) {
            ReplaceNode(N, Op0.getNode());
            return;
          }
          // 融合 (shl (zext i32 x), k)：zext 的 "slli 32 + srli 32" 与外层
          // 左移合并成 "slli 32 + srli 32-k" 两条，而不是三条。
          // 算术：((x<<32)>>32)<<k == (x<<32)>>(32-k)，k 在 1..31 时成立
          // （高位符号垃圾在 <<32 时被丢掉，右移 32-k 后正好落在 k..31+k）。
          if (OpcN == ISD::SHL && Amt < 32) {
            SDValue ZE = N->getOperand(0);
            if (ZE.getOpcode() == ISD::ZERO_EXTEND &&
                ZE.getOperand(0).getValueType() == MVT::i32) {
              SDValue X = ZE.getOperand(0);
              // 源已经零扩展（高 32 位为 0）时不需要 slli 32 清高位，
              // (zext x) << k 直接就是 x << k 一条。
              if (rmIsKnownZeroExtended(X, 32)) {
                ReplaceNode(N, CurDAG->getMachineNode(
                                   RM::SLLI, DL, MVT::i64,
                                   {X, CurDAG->getTargetConstant(Amt, DL,
                                                                 MVT::i64)}));
                return;
              }
              SDValue Sh32 = CurDAG->getTargetConstant(32, DL, MVT::i64);
              SDValue T = SDValue(CurDAG->getMachineNode(
                                      RM::SLLI, DL, MVT::i64, {X, Sh32}), 0);
              SDValue Sh2 =
                  CurDAG->getTargetConstant(32 - (int64_t)Amt, DL, MVT::i64);
              ReplaceNode(N, CurDAG->getMachineNode(RM::SRLI, DL, MVT::i64,
                                                    {T, Sh2}));
              return;
            }
          }
          unsigned IOp = OpcN == ISD::SHL   ? RM::SLLI
                         : OpcN == ISD::SRL ? RM::SRLI
                                            : RM::SRAI;
          SDValue Ops[] = {Op0, CurDAG->getTargetConstant(Amt, DL, MVT::i64)};
          ReplaceNode(N, CurDAG->getMachineNode(IOp, DL, VT, Ops));
          return;
        }
        // i32 常量移位：
        //  * SRA：srai 在符号扩展形态上直接给出正确结果（1 条）；
        //  * SHL：slli 后补 addiw 0 恢复符号扩展形态（2 条）；
        //  * SRL：slli 32 + srli 32+k（2 条，结果 bit31=0，零扩展即正确形态）。
        uint64_t Amt = C->getZExtValue() & 31;
        if (Amt == 0) {
          ReplaceNode(N, Op0.getNode());
          return;
        }
        SDValue A = CurDAG->getTargetConstant(Amt, DL, MVT::i64);
        if (OpcN == ISD::SRA) {
          SDValue Ops[] = {Op0, A};
          ReplaceNode(N, CurDAG->getMachineNode(RM::SRAI, DL, VT, Ops));
          return;
        }
        if (OpcN == ISD::SHL) {
          SDValue Ops[] = {Op0, A};
          SDValue T = SDValue(
              CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64, Ops), 0);
          SDValue Z = CurDAG->getTargetConstant(0, DL, MVT::i64);
          SDValue Ops2[] = {T, Z};
          ReplaceNode(N, CurDAG->getMachineNode(RM::ADDIW, DL, VT, Ops2));
          return;
        }
        // 位域提取的对称形式：(X & M) >>u32 C == (X >>u64 C) & (M >> C)。
        // M 的最高位不超过 bit31 时，64 位逻辑右移从 X 的符号扩展高位带进来
        // 的位全部落在掩码之外；结果 < 2^popcount(M>>C) <= 1024 非负，天然是
        // i32 的符号扩展规范形态。crc16/crcu16 的 `lshr i16 (x ^ crc), 8` 被
        // 合法化成 (and X, 0xFF00) >> 8（0xFF00 还要 lu12i+addi 物化），这个
        // 融合把它变成 srli + zext.b 两条（原来 5 条）。
        if (OpcN == ISD::SRL) {
          SDValue Src = N->getOperand(0);
          if (Src.getOpcode() == ISD::AND && Src.getNumOperands() == 2) {
            auto *CM = dyn_cast<ConstantSDNode>(Src.getOperand(1));
            SDValue A0 = Src.getOperand(0);
            if (!CM) {
              CM = dyn_cast<ConstantSDNode>(Src.getOperand(0));
              A0 = Src.getOperand(1);
            }
            if (CM) {
              uint64_t M = CM->getZExtValue();
              uint64_t Mask = M >> Amt;
              unsigned MBits = M ? (64 - llvm::countl_zero(M)) : 0;
              if (M && MBits <= 32 && Mask && Mask <= 1023) {
                SDValue S = SDValue(CurDAG->getMachineNode(
                                        RM::SRLI, DL, MVT::i64, {A0, A}), 0);
                if (Mask == 255) {
                  ReplaceNode(N,
                              CurDAG->getMachineNode(RM::ZEXT_B, DL, VT, S));
                  return;
                }
                SDValue Mv = CurDAG->getTargetConstant(Mask, DL, MVT::i64);
                ReplaceNode(N,
                            CurDAG->getMachineNode(RM::ANDI, DL, VT, {S, Mv}));
                return;
              }
            }
          }
          // 操作数已知零扩展到 32 位以内（例如 lhu 的结果）：64 位逻辑右移
          // 不会从高位带进任何符号垃圾，一条 srli 就是完整的 i32 逻辑右移。
          if (rmIsKnownZeroExtended(N->getOperand(0), 32)) {
            SDValue Ops[] = {Op0, A};
            ReplaceNode(N, CurDAG->getMachineNode(RM::SRLI, DL, VT, Ops));
            return;
          }
        }
        SDValue Sh32 = CurDAG->getTargetConstant(32, DL, MVT::i64);
        SDValue Ops[] = {Op0, Sh32};
        SDValue T = SDValue(
            CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64, Ops), 0);
        SDValue Sh2 = CurDAG->getTargetConstant(32 + (int64_t)Amt, DL, MVT::i64);
        SDValue Ops2[] = {T, Sh2};
        ReplaceNode(N, CurDAG->getMachineNode(RM::SRLI, DL, VT, Ops2));
        return;
      }
    }
    unsigned Opc = 0;
    switch (OpcN) {
    case ISD::ADD: Opc = Is32 ? RM::ADDW : RM::ADD; break;
    case ISD::SUB: Opc = Is32 ? RM::SUBW : RM::SUB; break;
    case ISD::AND: Opc = RM::AND; break;
    case ISD::OR:  Opc = RM::OR; break;
    case ISD::XOR: Opc = RM::XOR; break;
    case ISD::MUL: Opc = Is32 ? RM::MULW : RM::MUL; break;
    case ISD::SHL: Opc = Is32 ? RM::SLLW : RM::SLL; break;
    case ISD::SRA: Opc = Is32 ? RM::SRAW : RM::SRA; break;
    default:       Opc = Is32 ? RM::SRLW : RM::SRL; break;
    }
    // srlw 也按手册把 32 位结果符号扩展，结果已是 i32 规范形态。
    SDValue Ops[] = {Op0, Op1};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, VT, Ops));
    return;
  }
  // 框架的 InstrEmitter 负责把 CopyFromReg/CopyToReg 变成机器 COPY，
  // 选择器只需把它们标记为已选择。
  case RMISD::ADDR: {
    // Symbol address: one machine pseudo expanded by the AsmPrinter into
    // auipc + 3 x addi so that the linker sees a single 16-byte sequence.
    SDValue Addr = N->getOperand(0);
    ReplaceNode(N, CurDAG->getMachineNode(RM::LA_CG, DL,
                                          N->getValueType(0), Addr));
    return;
  }
  case RMISD::GOT_ADDR: {
    // PIC 的 GOT 槽地址：auipc+addi（R_RM_GOT_PCREL），结果 = GOT 槽地址。
    SDValue Addr = N->getOperand(0);
    ReplaceNode(N, CurDAG->getMachineNode(RM::GOT_CG, DL,
                                          N->getValueType(0), Addr));
    return;
  }
  case RMISD::TLS_IE_ADDR: {
    // TLS IE（PIC）：TLS_IE_CG 展开为 auipc+addi（R_RM_TLS_IE_PCREL）。
    SDValue Addr = N->getOperand(0);
    ReplaceNode(N, CurDAG->getMachineNode(RM::TLS_IE_CG, DL,
                                          N->getValueType(0), Addr));
    return;
  }
  case RMISD::TLS_GD_ADDR: {
    // TLS GD：TLS_GD_CG 由 AsmPrinter 展开为 auipc+addi（带 R_RM_TLS_GD_PCREL）。
    SDValue Addr = N->getOperand(0);
    ReplaceNode(N, CurDAG->getMachineNode(RM::TLS_GD_CG, DL,
                                          N->getValueType(0), Addr));
    return;
  }
  case RMISD::TLS_ADDR: {
    // TLS local-exec：TLS_LE_CG 由 AsmPrinter 展开为
    // lu12i+addi+addi+add tp（带 R_RM_TLS_TPREL）。
    SDValue Addr = N->getOperand(0);
    ReplaceNode(N, CurDAG->getMachineNode(RM::TLS_LE_CG, DL,
                                          N->getValueType(0), Addr));
    return;
  }
  case ISD::CONDCODE:
  case ISD::RegisterMask:
  case ISD::CopyFromReg:
  case ISD::CopyToReg:
  case ISD::EntryToken:
  case ISD::BasicBlock:
  case ISD::TargetConstant:
  case ISD::TargetGlobalAddress:
  case ISD::TargetGlobalTLSAddress:
  case ISD::TargetExternalSymbol:
  case ISD::TargetBlockAddress:
  case ISD::TargetJumpTable:
  case ISD::TargetConstantPool:
  case ISD::TokenFactor:
  case ISD::EH_LABEL:
  case ISD::LIFETIME_START:
  case ISD::LIFETIME_END:
    N->setNodeId(-1);
    return;
  // C11 atomic RMW（i32/i64）：直接选择到 ISA 的 AMO 指令。
  // 节点形式：{chain, ptr, val} -> {value, chain}；AMO 指令操作数顺序是 (val, ptr)。
  // i32 用 amo*.w（硬件把旧值 SExt32 到 rd，正好是 RM 的 i32 规范形态）。
  // 顺序：release 前/acquire 后插 fence（monotonic 不插）。
  case ISD::ATOMIC_LOAD_ADD:
  case ISD::ATOMIC_LOAD_AND:
  case ISD::ATOMIC_LOAD_OR:
  case ISD::ATOMIC_LOAD_XOR:
  case ISD::ATOMIC_LOAD_MAX:
  case ISD::ATOMIC_LOAD_MIN:
  case ISD::ATOMIC_LOAD_UMAX:
  case ISD::ATOMIC_LOAD_UMIN:
  case ISD::ATOMIC_SWAP: {
    const bool Is32 = N->getValueType(0) == MVT::i32;
    auto *AN = cast<AtomicSDNode>(N);
    const AtomicOrdering Succ = AN->getSuccessOrdering();
    const bool FenceBefore = rmAtomicNeedsRelease(Succ);
    const bool FenceAfter = rmAtomicNeedsAcquire(Succ);
    unsigned Opc = 0;
    switch (N->getOpcode()) {
    case ISD::ATOMIC_LOAD_ADD: Opc = Is32 ? RM::AMOADD_W : RM::AMOADD_D; break;
    case ISD::ATOMIC_LOAD_AND: Opc = Is32 ? RM::AMOAND_W : RM::AMOAND_D; break;
    case ISD::ATOMIC_LOAD_OR: Opc = Is32 ? RM::AMOOR_W : RM::AMOOR_D; break;
    case ISD::ATOMIC_LOAD_XOR: Opc = Is32 ? RM::AMOXOR_W : RM::AMOXOR_D; break;
    case ISD::ATOMIC_LOAD_MAX: Opc = Is32 ? RM::AMOMAX_W : RM::AMOMAX_D; break;
    case ISD::ATOMIC_LOAD_MIN: Opc = Is32 ? RM::AMOMIN_W : RM::AMOMIN_D; break;
    case ISD::ATOMIC_LOAD_UMAX: Opc = Is32 ? RM::AMOMAXU_W : RM::AMOMAXU_D; break;
    case ISD::ATOMIC_LOAD_UMIN: Opc = Is32 ? RM::AMOMINU_W : RM::AMOMINU_D; break;
    case ISD::ATOMIC_SWAP: Opc = Is32 ? RM::AMOSWAP_W : RM::AMOSWAP_D; break;
    }
    SDValue Chain = N->getOperand(0);
    SDValue Ptr = N->getOperand(1);
    SDValue Val = N->getOperand(2);
    if (FenceBefore)
      Chain = SDValue(CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, Chain), 0);
    SDValue Ops[] = {Val, Ptr, Chain};
    SDNode *AMO = CurDAG->getMachineNode(
        Opc, DL, {Is32 ? MVT::i32 : MVT::i64, MVT::Other}, Ops);
    SDValue OutChain = SDValue(AMO, 1);
    if (FenceAfter)
      OutChain = SDValue(
          CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, OutChain), 0);
    // 必须逐结果替换：若先 ReplaceNode(N, AMO) 再对 AMO:1 做 RAUW，会把新建
    // end-fence 自己的 chain 操作数也换成自己（自环），导致链/指令被删。
    ReplaceUses(SDValue(N, 0), SDValue(AMO, 0));
    ReplaceUses(SDValue(N, 1), OutChain);
    CurDAG->RemoveDeadNode(N);
    return;
  }
  case ISD::ATOMIC_CMP_SWAP: {
    // {chain, ptr, cmp, swap} -> {old, chain}；cas 的 rd 是"期望值输入 /
    // 旧值输出"（TableGen 里用 Constraints 把 $rd_wb 绑到 $rd），
    // 选择器操作数顺序是 (rd=cmp, rs2=swap, rs1=ptr)；结果 rd 即旧值。
    // 顺序：成功 ordering 为 release 时前插 fence；成功或失败 ordering 为
    // acquire 时后插 fence（保守：失败路径也发）。
    auto *AN = cast<AtomicSDNode>(N);
    const AtomicOrdering Succ = AN->getSuccessOrdering();
    const AtomicOrdering Fail = AN->getFailureOrdering();
    const bool FenceBefore = rmAtomicNeedsRelease(Succ);
    const bool FenceAfter =
        rmAtomicNeedsAcquire(Succ) || rmAtomicNeedsAcquire(Fail);
    SDValue Chain = N->getOperand(0);
    SDValue Ptr = N->getOperand(1);
    SDValue Cmp = N->getOperand(2);
    SDValue New = N->getOperand(3);
    EVT VT = N->getValueType(0);
    unsigned Opc = (VT == MVT::i32) ? RM::CAS_W : RM::CAS_D;
    if (FenceBefore)
      Chain = SDValue(CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, Chain), 0);
    SDValue Ops[] = {Cmp, New, Ptr, Chain};
    SDNode *CAS = CurDAG->getMachineNode(Opc, DL, {VT, MVT::Other}, Ops);
    SDValue OutChain = SDValue(CAS, 1);
    if (FenceAfter)
      OutChain = SDValue(
          CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, OutChain), 0);
    ReplaceUses(SDValue(N, 0), SDValue(CAS, 0));
    ReplaceUses(SDValue(N, 1), OutChain);
    CurDAG->RemoveDeadNode(N);
    return;
  }
  case ISD::ATOMIC_LOAD: {
    // {chain, ptr} -> {value, chain}。节点里带 MemoryVT 与 ordering。
    // 8/16 位结果已被类型合法化提升成 i32（MemVT 仍是 i8/i16）；按 MemVT 选
    // 载荷宽度、按 ExtType 选符号/零扩展。
    auto *AN = cast<AtomicSDNode>(N);
    MVT MemVT = AN->getMemoryVT().getSimpleVT();
    EVT ResVT = N->getValueType(0);
    const ISD::LoadExtType ET = AN->getExtensionType();
    unsigned Opc = 0;
    if (MemVT == MVT::i64 || MemVT == MVT::f64) Opc = RM::LD;
    else if (MemVT == MVT::i32 || MemVT == MVT::f32) Opc = RM::LW;
    else if (MemVT == MVT::i16) Opc = (ET == ISD::SEXTLOAD) ? RM::LH : RM::LHU;
    else if (MemVT == MVT::i8 || MemVT == MVT::i1)
      Opc = (ET == ISD::SEXTLOAD) ? RM::LB : RM::LBU;
    else break;
    SDValue Chain = N->getOperand(0);
    SDValue Ptr = AN->getBasePtr();
    const AtomicOrdering Ord = AN->getSuccessOrdering();
    if (rmAtomicNeedsRelease(Ord))
      Chain = SDValue(CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, Chain), 0);
    SDValue FoldedBase;
    int64_t ImmOff;
    unsigned MemBytes = (unsigned)(MemVT.getSizeInBits() / 8);
    FoldMemAddress(Ptr, /*NodeOff=*/0, MemBytes, FoldedBase, ImmOff);
    SDValue Base, Off;
    MaterializeMemOperands(FoldedBase, ImmOff, MemBytes, Base, Off);
    SDValue Ops[] = {Off, Base, Chain};
    SDNode *LD = CurDAG->getMachineNode(Opc, DL, {ResVT, MVT::Other}, Ops);
    SDValue OutChain = SDValue(LD, 1);
    if (rmAtomicNeedsAcquire(Ord))
      OutChain = SDValue(
          CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, OutChain), 0);
    ReplaceUses(SDValue(N, 0), SDValue(LD, 0));
    ReplaceUses(SDValue(N, 1), OutChain);
    CurDAG->RemoveDeadNode(N);
    return;
  }
  case ISD::ATOMIC_STORE: {
    // {chain, val, ptr} -> {chain}。按 MemoryVT 选存储宽度；8/16 位的值是
    // 提升后的宽值，SB/SH 只写低 8/16 位，天然截断（与普通 STORE 相同）。
    auto *AN = cast<AtomicSDNode>(N);
    MVT MemVT = AN->getMemoryVT().getSimpleVT();
    unsigned Opc = 0;
    if (MemVT == MVT::i64 || MemVT == MVT::f64) Opc = RM::SD;
    else if (MemVT == MVT::i32 || MemVT == MVT::f32) Opc = RM::SW;
    else if (MemVT == MVT::i16) Opc = RM::SH;
    else if (MemVT == MVT::i8 || MemVT == MVT::i1) Opc = RM::SB;
    else break;
    SDValue Chain = N->getOperand(0);
    SDValue Val = AN->getVal();
    SDValue Ptr = AN->getBasePtr();
    const AtomicOrdering Ord = AN->getSuccessOrdering();
    if (rmAtomicNeedsRelease(Ord))
      Chain = SDValue(CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, Chain), 0);
    SDValue FoldedBase;
    int64_t ImmOff;
    unsigned MemBytes = (unsigned)(MemVT.getSizeInBits() / 8);
    FoldMemAddress(Ptr, /*NodeOff=*/0, MemBytes, FoldedBase, ImmOff);
    SDValue Base, Off;
    MaterializeMemOperands(FoldedBase, ImmOff, MemBytes, Base, Off);
    SDValue Ops[] = {Off, Base, Val, Chain};
    EVT ResTys[] = {MVT::Other};
    SDNode *ST = CurDAG->getMachineNode(Opc, DL, ResTys, Ops);
    SDValue OutChain = SDValue(ST, 0);
    if (rmAtomicNeedsAcquire(Ord))
      OutChain = SDValue(
          CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, OutChain), 0);
    ReplaceUses(SDValue(N, 0), OutChain);
    CurDAG->RemoveDeadNode(N);
    return;
  }
  case ISD::ATOMIC_FENCE: {
    // __atomic_thread_fence / atomic fence：直接发 FENCE 指令（单核下是屏障语义）。
    SDValue Chain = N->getOperand(0);
    SDValue Ops[] = {Chain};
    SDNode *F = CurDAG->getMachineNode(RM::FENCE, DL, MVT::Other, Ops);
    ReplaceNode(N, F);
    return;
  }
  case ISD::FREEZE:
    // freeze 对确定性的标量运算没有额外语义：直接透传操作数。
    ReplaceUses(SDValue(N, 0), N->getOperand(0));
    CurDAG->RemoveDeadNode(N);
    return;
  case ISD::AssertSext:
  case ISD::AssertZext:
  case ISD::AssertAlign:
    ReplaceUses(SDValue(N, 0), N->getOperand(0));
    CurDAG->RemoveDeadNode(N);
    return;
  case ISD::UNDEF:
    ReplaceNode(N, CurDAG->getMachineNode(TargetOpcode::IMPLICIT_DEF, DL,
                                          N->getValueType(0)));
    return;
  case ISD::LOAD: {
    auto *LN = cast<LoadSDNode>(N);
    if (LN->getAddressingMode() != ISD::UNINDEXED)
      break;
    MVT MemVT = LN->getMemoryVT().getSimpleVT();
    MVT ResVT = N->getValueType(0).getSimpleVT();
    const bool SExtLoad = LN->getExtensionType() == ISD::SEXTLOAD;
    unsigned Opc;
    if (MemVT == MVT::i64 || MemVT == MVT::f64) {
      Opc = RM::LD;
    } else if (MemVT == MVT::i32) {
      // i32 结果：lw 的符号扩展正好得到"符号扩展形态"；i64 结果按扩展类型
      // 选 lw（sext）或 lwu（zext/anyext）。
      Opc = (ResVT == MVT::i32 || SExtLoad) ? RM::LW : RM::LWU;
    } else if (MemVT == MVT::f32) {
      // f32 用 lw 载入：FP 运算只看低 32 位，而符号扩展后的上半部让
      // f32->i32 的 bitcast 之后仍是符号扩展形态。
      Opc = RM::LW;
    } else if (MemVT == MVT::i16) {
      // sext 载入用 lh；zext 与 anyext 都用 lhu（与 RISC-V "prefer unsigned"
      // 一致）：lhu 把高位定为零，DAG 层就能证明 zext 掩码多余
      // （见 rmIsKnownZeroExtended / PerformDAGCombine）。anyext 的高位本无定义，
      // 选零扩展是合法细化，且 0..65535 在寄存器里就是规范形态。
      Opc = (LN->getExtensionType() == ISD::SEXTLOAD) ? RM::LH : RM::LHU;
    } else if (MemVT == MVT::i8) {
      Opc = (LN->getExtensionType() == ISD::SEXTLOAD) ? RM::LB : RM::LBU;
    } else if (MemVT == MVT::i1) {
      // i1 载入：内存里占一个字节，合法值只有 0/1（别的字节是 poison），
      // 所以按 i8 零扩展载入即可。以前这里落到 break，节点根本没被选中，
      // MIR 里变成 COPY $noreg，后续 PeepholeOptimizer 遇到 $noreg 直接
      // 段错误（Mälardalen sqrt / lms 的崩溃就是这么来的）。
      // 把 MemVT 改成 i8，后面按 1 字节算地址偏移和存宽度。
      Opc = RM::LBU;
      MemVT = MVT::i8;
    } else {
      break;
    }
    // Volatile loads must use the hasSideEffects=1 form so the optimizer
    // cannot move, merge, or remove them.
    if (cast<MemSDNode>(N)->isVolatile()) {
      switch (Opc) {
      case RM::LB: Opc = RM::LB_V; break;
      case RM::LBU: Opc = RM::LBU_V; break;
      case RM::LH: Opc = RM::LH_V; break;
      case RM::LHU: Opc = RM::LHU_V; break;
      case RM::LW: Opc = RM::LW_V; break;
      case RM::LWU: Opc = RM::LWU_V; break;
      case RM::LD: Opc = RM::LD_V; break;
      default: break;
      }
    }
    int64_t NodeOff = 0;
    if (auto *C = dyn_cast<ConstantSDNode>(N->getOperand(2)))
      NodeOff = C->getSExtValue();
    // 寄存器变址寻址：地址是 (add base, index)（两端都不是常量）、也没有额外
    // 常量偏移时，直接用 lbx/lhx/lwx/ldx 一条指令完成 base+index。否则 LSR 把
    // 两个归纳变量合并成 base+index 之后这里要先算一条 add。
    if (NodeOff == 0 && !cast<MemSDNode>(N)->isVolatile()) {
      SDValue Addr = N->getOperand(1);
      if (Addr.getOpcode() == ISD::ADD &&
          !isa<ConstantSDNode>(Addr.getOperand(0)) &&
          !isa<ConstantSDNode>(Addr.getOperand(1))) {
        unsigned XOpc = 0;
        switch (Opc) {
        case RM::LB: XOpc = RM::LBX; break;
        case RM::LBU: XOpc = RM::LBUX; break;
        case RM::LH: XOpc = RM::LHX; break;
        case RM::LHU: XOpc = RM::LHUX; break;
        case RM::LW: XOpc = RM::LWX; break;
        case RM::LWU: XOpc = RM::LWUX; break;
        case RM::LD: XOpc = RM::LDX; break;
        default: break;
        }
        if (XOpc) {
          SDValue Ops[] = {Addr.getOperand(0), Addr.getOperand(1),
                           N->getOperand(0)};
          EVT ResTys[] = {N->getValueType(0), MVT::Other};
          ReplaceNode(N, CurDAG->getMachineNode(XOpc, DL, ResTys, Ops));
          return;
        }
      }
    }
    SDValue FoldedBase;
    int64_t ImmOff;
    unsigned MemBytes = (unsigned)(MemVT.getSizeInBits() / 8);
    FoldMemAddress(N->getOperand(1), NodeOff, MemBytes, FoldedBase, ImmOff);
    SDValue Base, Off;
    MaterializeMemOperands(FoldedBase, ImmOff, MemBytes, Base, Off);
    SDValue Ops[] = {Off, Base, N->getOperand(0)};
    EVT ResTys[] = {N->getValueType(0), MVT::Other};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, ResTys, Ops));
    return;
  }
  case ISD::STORE: {
    auto *SN = cast<StoreSDNode>(N);
    MVT MemVT = SN->getMemoryVT().getSimpleVT();
    // 窄类型存储（i8/i16/i32/f32）在合法化后是"截断存储"：值被提升为 i64，
    // 而 SB/SH/SW 只写寄存器的低 8/16/32 位，天然就是截断语义。
    unsigned Opc;
    if (MemVT == MVT::i64 || MemVT == MVT::f64) Opc = RM::SD;
    else if (MemVT == MVT::i32 || MemVT == MVT::f32) Opc = RM::SW;
    else if (MemVT == MVT::i16) Opc = RM::SH;
    else if (MemVT == MVT::i8) Opc = RM::SB;
    else if (MemVT == MVT::i1) {
      // i1 存储：写一个字节（值域 0/1）。同 load 侧，以前落到 break 会让
      // 节点留在 DAG 里没被选中。把 MemVT 降到 i8 之后按 1 字节写。
      Opc = RM::SB;
      MemVT = MVT::i8;
    } else break;
    if (cast<MemSDNode>(N)->isVolatile()) {
      switch (Opc) {
      case RM::SB: Opc = RM::SB_V; break;
      case RM::SH: Opc = RM::SH_V; break;
      case RM::SW: Opc = RM::SW_V; break;
      case RM::SD: Opc = RM::SD_V; break;
      default: break;
      }
    }
    int64_t NodeOff = 0;
    if (auto *C = dyn_cast<ConstantSDNode>(N->getOperand(3)))
      NodeOff = C->getSExtValue();
    // 同 LOAD：sbx/shx/swx/sdx 一条指令完成 base+index。
    if (NodeOff == 0 && !cast<MemSDNode>(N)->isVolatile()) {
      SDValue Addr = N->getOperand(2);
      if (Addr.getOpcode() == ISD::ADD &&
          !isa<ConstantSDNode>(Addr.getOperand(0)) &&
          !isa<ConstantSDNode>(Addr.getOperand(1))) {
        unsigned XOpc = 0;
        switch (Opc) {
        case RM::SB: XOpc = RM::SBX; break;
        case RM::SH: XOpc = RM::SHX; break;
        case RM::SW: XOpc = RM::SWX; break;
        case RM::SD: XOpc = RM::SDX; break;
        default: break;
        }
        if (XOpc) {
          // s?x 的操作数顺序：rs1(base), rs2(index), rd(被存的值), chain
          SDValue Ops[] = {Addr.getOperand(0), Addr.getOperand(1),
                           N->getOperand(1), N->getOperand(0)};
          EVT ResTys[] = {MVT::Other};
          ReplaceNode(N, CurDAG->getMachineNode(XOpc, DL, ResTys, Ops));
          return;
        }
      }
    }
    SDValue FoldedBase;
    int64_t ImmOff;
    unsigned MemBytes = (unsigned)(MemVT.getSizeInBits() / 8);
    FoldMemAddress(N->getOperand(2), NodeOff, MemBytes, FoldedBase, ImmOff);
    SDValue Base, Off;
    MaterializeMemOperands(FoldedBase, ImmOff, MemBytes, Base, Off);
    SDValue Ops[] = {Off, Base, N->getOperand(1), N->getOperand(0)};
    EVT ResTys[] = {MVT::Other};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, ResTys, Ops));
    return;
  }
  case ISD::JumpTable: {
    // 跳转表地址值：用 LA_CG（auipc + 3 x addi）物化表符号地址。
    // 同时强制发出各目标块的标签：表项是 .LBB - .LJTI 的同段标签差，
    // 汇编器需要块符号已定义才能折叠成常量（否则会产生不支持的数据重定位）。
    auto *JN = cast<JumpTableSDNode>(N);
    if (MachineJumpTableInfo *MJTI = CurDAG->getMachineFunction().getJumpTableInfo())
      for (MachineBasicBlock *MBB : MJTI->getJumpTables()[JN->getIndex()].MBBs)
        MBB->setLabelMustBeEmitted();
    SDValue Tgt = CurDAG->getTargetJumpTable(JN->getIndex(), MVT::i64);
    ReplaceNode(N, CurDAG->getMachineNode(RM::LA_CG, DL, MVT::i64, Tgt));
    return;
  }
  case ISD::BR_JT: {
    // BR_JT(chain, jt, index)：table = &jumptable; target = ld(table + index*8); jr target
    SDValue Chain = N->getOperand(0);
    SDValue JT = N->getOperand(1);
    SDValue Idx = N->getOperand(2);
    auto TC = [&](int64_t v) {
      return CurDAG->getTargetConstant(v, DL, MVT::i64);
    };
    // Op1 是已选好的跳转表地址（ISD::JumpTable -> LA_CG）。
    SDValue Table = JT;
    // 表项是 4 字节“相对表基址”的标签差
    SDValue Shift = SDValue(CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64,
                                                   {Idx, TC(2)}), 0);
    SDValue Addr = SDValue(CurDAG->getMachineNode(RM::ADD, DL, MVT::i64,
                                                  {Table, Shift}), 0);
    EVT ResTys[] = {MVT::i64, MVT::Other};
    // lw：符号扩展的 32 位相对偏移（表在函数体之后，表项为负）
    SDValue Ld = SDValue(
        CurDAG->getMachineNode(RM::LW, DL, ResTys, {TC(0), Addr, Chain}), 0);
    SDValue Off = Ld.getValue(0);
    SDValue LdChain = Ld.getValue(1);
    SDValue Target = SDValue(
        CurDAG->getMachineNode(RM::ADD, DL, MVT::i64, {Table, Off}), 0);
    SDValue Ops[] = {Target, LdChain};
    ReplaceNode(N, CurDAG->getMachineNode(RM::BRIND, DL, MVT::Other, Ops));
    return;
  }
  case ISD::BRIND: {
    SDValue Ops[] = {N->getOperand(1), N->getOperand(0)};
    ReplaceNode(N, CurDAG->getMachineNode(RM::BRIND, DL, MVT::Other, Ops));
    return;
  }
  case ISD::BR: {
    // 机器节点的 chain 必须放在操作数列表最后
    ReplaceNode(N, CurDAG->getMachineNode(RM::B, DL, MVT::Other,
                                          N->getOperand(1), N->getOperand(0)));
    return;
  }
  case RMISD::CSEL: {
    // (trueVal, falseVal, cond) -> csel 一条指令。
    // cond 的操作数类是 CReg（r0-r15），InstrEmitter 在需要时插一条 COPY 把
    // 条件搬进某个条件寄存器；寄存器分配器再把这条 COPY 向前折叠进比较指令的
    // 目的寄存器，于是比较直接写 cN、csel 直接读 cN，不同条件落到不同寄存器，
    // 不再像旧实现那样全部挤进 r15。
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1), N->getOperand(2)};
    ReplaceNode(N, CurDAG->getMachineNode(RM::CSEL, DL, N->getValueType(0), Ops));
    return;
  }
  case RMISD::BR_CC: {
    ISD::CondCode CC = (ISD::CondCode)cast<ConstantSDNode>(N->getOperand(3))->getZExtValue();
    unsigned Opc = 0;
    bool Swap = false;
    switch (CC) {
    case ISD::SETEQ: Opc = RM::BEQ; break;
    case ISD::SETNE: Opc = RM::BNE; break;
    case ISD::SETLT: Opc = RM::BLT; break;
    case ISD::SETGE: Opc = RM::BGE; break;
    case ISD::SETULT: Opc = RM::BLTU; break;
    case ISD::SETUGE: Opc = RM::BGEU; break;
    // 左大于/小于等于：交换操作数后用 BLT/BGE，避免依赖 ISA 的 BGT/BLE 别名语义
    case ISD::SETGT: Opc = RM::BLT; Swap = true; break;
    case ISD::SETLE: Opc = RM::BGE; Swap = true; break;
    case ISD::SETUGT: Opc = RM::BLTU; Swap = true; break;
    case ISD::SETULE: Opc = RM::BGEU; Swap = true; break;
    default:
      errs() << "RM ISel: unsupported branch cc " << (int)CC << ": ";
      N->print(errs(), CurDAG);
      errs() << "\n";
      report_fatal_error("unsupported branch cc");
    }
    SDValue L = N->getOperand(1), R = N->getOperand(2);
    if (Swap)
      std::swap(L, R);
    SDValue Ops[] = {L, R, N->getOperand(4), N->getOperand(0)};  // chain 最后
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::Other, Ops));
    return;
  }
  // M6 调用帧伪指令：CALLSEQ_START/END -> ADJCALLSTACKDOWN/UP。
  // 没有走 TableGen 的 pattern 匹配（本后端用自定义 Select），所以在这里
  // 手工生成机器节点；伪指令随后由 RMFrameLowering 删除（出栈参数区已算进
  // 本函数栈帧）。
  case ISD::CALLSEQ_START: {
    assert(N->getNumOperands() == 3 && "callseq_start operand count");
    SDValue Amt1 = N->getOperand(1);
    SDValue Amt2 = N->getOperand(2);
    SDValue Chain = N->getOperand(0);
    SDValue Ops[] = {Amt1, Amt2, Chain};
    EVT ResTys[] = {MVT::Other, MVT::Glue};
    ReplaceNode(N, CurDAG->getMachineNode(RM::ADJCALLSTACKDOWN, DL, ResTys, Ops));
    return;
  }
  case ISD::CALLSEQ_END: {
    SDValue Amt1 = N->getOperand(1);
    SDValue Amt2 = N->getOperand(2);
    SDValue Chain = N->getOperand(0);
    SmallVector<SDValue, 4> Ops = {Amt1, Amt2, Chain};
    if (N->getNumOperands() > 3)   // InGlue
      Ops.push_back(N->getOperand(3));
    EVT ResTys[] = {MVT::Other, MVT::Glue};
    ReplaceNode(N, CurDAG->getMachineNode(RM::ADJCALLSTACKUP, DL, ResTys, Ops));
    return;
  }
  case RMISD::CALL: {
    // 操作数：callee、隐式使用的参数寄存器...、chain（chain 必须最后）。
    // 中间那些 RegisterSDNode 由 InstrEmitter 变成调用指令的隐式使用。
    SmallVector<SDValue, 12> Ops;
    SDValue Callee = N->getOperand(0);
    Ops.push_back(Callee);
    unsigned E = N->getNumOperands() - 1;
    for (unsigned I = 1; I != E; ++I)
      Ops.push_back(N->getOperand(I));
    Ops.push_back(N->getOperand(E));  // chain
    EVT ResTys[] = {MVT::Other, MVT::Glue};
    bool Sym = Callee.getOpcode() == ISD::TargetGlobalAddress ||
               Callee.getOpcode() == ISD::TargetExternalSymbol;
    ReplaceNode(N, CurDAG->getMachineNode(Sym ? RM::BL : RM::CALLR, DL,
                                          ResTys, Ops));
    return;
  }
  case RMISD::RET: {
    // DAG 操作数：chain、[glue]、返回寄存器（DAG.getRegister 的 Register 节点）。
    // 机器节点的操作数顺序必须是 [Register 节点..., chain, (glue)]：InstrEmitter
    // 会把 chain/glue 之前的 Register 节点变成 RET 的隐式使用（r21、r22），
    // 保证返回寄存器的 COPY 不会被删掉（2 寄存器返回 / i128 返回必需）。
    SmallVector<SDValue, 8> Ops;
    SDValue ChainOp, GlueOp;
    for (unsigned I = 0, E = N->getNumOperands(); I != E; ++I) {
      SDValue Op = N->getOperand(I);
      if (Op.getOpcode() == ISD::Register)
        Ops.push_back(Op);
      else if (Op.getValueType() == MVT::Other)
        ChainOp = Op;
      else if (Op.getValueType() == MVT::Glue)
        GlueOp = Op;
    }
    if (!ChainOp.getNode())
      ChainOp = N->getOperand(0);
    Ops.push_back(ChainOp);
    if (GlueOp.getNode())
      Ops.push_back(GlueOp);
    ReplaceNode(N, CurDAG->getMachineNode(RM::RET, DL, MVT::Other, Ops));
    return;
  }
  // 内联汇编：RM 的 ecall/syscall 包装、屏障、读写控制寄存器都靠它。
  // """
  // 框架里由 SelectionDAGISel::Select_INLINEASM 处理，但那是 private 成员，
  // 而 RM 的 Select 完整覆盖了框架的分发，所以这里照抄它的逻辑。
  // 内联汇编的操作数里带 MDNode（!srcloc 之类），框架会把它们直接标记为已选择。
  case ISD::MDNODE_SDNODE:
  case ISD::PREFETCH:
    N->setNodeId(-1);
    return;
  case ISD::INLINEASM:
  case ISD::INLINEASM_BR: {
    std::vector<SDValue> Ops(N->op_begin(), N->op_end());
    SelectInlineAsmMemoryOperands(Ops, DL);
    const EVT VTs[] = {MVT::Other, MVT::Glue};
    SDValue New = CurDAG->getNode(N->getOpcode(), DL, VTs, Ops);
    New->setNodeId(-1);
    ReplaceUses(N, New.getNode());
    CurDAG->RemoveDeadNode(N);
    return;
  }
  default:
    errs() << "RM ISel: cannot select node ";
    N->print(errs(), CurDAG);
    errs() << "\n";
    report_fatal_error("RM ISel: cannot select node");
  }
}

bool RMDAGToDAGISel::SelectInlineAsmMemoryOperand(
    const SDValue &Op, const InlineAsm::ConstraintCode ConstraintID,
    std::vector<SDValue> &OutOps) {
  switch (ConstraintID) {
  case InlineAsm::ConstraintCode::m:
  case InlineAsm::ConstraintCode::o:
  case InlineAsm::ConstraintCode::Q:
  case InlineAsm::ConstraintCode::Z:
    // 简单内存操作数：地址已经是一个可直接用于访存的 SDValue。
    OutOps.push_back(Op);
    return false;
  default:
    break;
  }
  return true;
}

FunctionPass *llvm::createRMISelDag(RMTargetMachine &TM, CodeGenOptLevel OptLevel) {
  return new RMDAGToDAGISelLegacy(TM, OptLevel);
}