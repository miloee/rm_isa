//===- RMISelDAGToDAG.cpp - RM DAG->DAG pattern selection --*- C++ -*-===//
#include "RMISelLowering.h"
#include "RM.h"
#include "RMTargetMachine.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/Support/Debug.h"

using namespace llvm;

namespace {
class RMDAGToDAGISel : public SelectionDAGISel {
public:
  RMDAGToDAGISel(RMTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  void Select(SDNode *N) override;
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
  auto FoldMemAddress = [&](SDValue Base, int64_t NodeOff, SDValue &OutBase,
                            int64_t &OutOff) {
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
    if (Total < -2000 || Total > 2000)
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
    ReplaceNode(N, CurDAG->getMachineNode(RM::MV, DL, DstVT, Ops));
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
    if (VT != MVT::i64)
      Fail("bit count type");
    unsigned Opc = N->getOpcode();
    unsigned MOpc = Opc == ISD::CTLZ ? RM::CLZ
                   : Opc == ISD::CTTZ ? RM::CTZ : RM::CPOP;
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
    unsigned Opc;
    if (SrcVT == MVT::i32) {
      // 先符号/零扩展成 i64（slli 32 + srai 32）
      unsigned ShOpc = RM::SLLI;
      SDValue Ops1[] = {N->getOperand(0), CurDAG->getTargetConstant(32, DL, MVT::i64)};
      SDValue Wide = SDValue(CurDAG->getMachineNode(ShOpc, DL, MVT::i64, Ops1), 0);
      if (Sgn) {
        SDValue Ops2[] = {Wide, CurDAG->getTargetConstant(32, DL, MVT::i64)};
        Wide = SDValue(CurDAG->getMachineNode(RM::SRAI, DL, MVT::i64, Ops2), 0);
      } else {
        SDValue Ops2[] = {Wide, CurDAG->getTargetConstant(32, DL, MVT::i64)};
        Wide = SDValue(CurDAG->getMachineNode(RM::SRLI, DL, MVT::i64, Ops2), 0);
      }
      SDValue Opc2 = Wide;
      Opc = DstVT == MVT::f64 ? (Sgn ? RM::FCVT_D_L : RM::FCVT_D_LU)
                              : (Sgn ? RM::FCVT_S_L : RM::FCVT_S_LU);
      SDValue Ops[] = {Opc2};
      ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, DstVT, Ops));
      return;
    }
    Opc = DstVT == MVT::f64 ? (Sgn ? RM::FCVT_D_L : RM::FCVT_D_LU)
                            : (Sgn ? RM::FCVT_S_L : RM::FCVT_S_LU);
    SDValue Ops[] = {N->getOperand(0)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, DstVT, Ops));
    return;
  }
  case ISD::FP_TO_SINT: case ISD::FP_TO_UINT: {
    MVT SrcVT = N->getOperand(0).getSimpleValueType();
    bool Sgn = N->getOpcode() == ISD::FP_TO_SINT;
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
      } else {
        Cmp = SDValue(CurDAG->getMachineNode(CmpOpc, DL, MVT::i64, {L, R}), 0);
      }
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
  // 除法/取余：RM 有 div/divu/rem/remu（i32 值已提升为 i64，结果再截断）
  case ISD::SDIV: case ISD::UDIV: case ISD::SREM: case ISD::UREM: {
    unsigned Opc;
    switch (N->getOpcode()) {
    case ISD::SDIV: Opc = RM::DIV; break;
    case ISD::UDIV: Opc = RM::DIVU; break;
    case ISD::SREM: Opc = RM::REM; break;
    default: Opc = RM::REMU; break;
    }
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::i64, Ops));
    return;
  }
  // 窄类型扩展（C 前端会给 i8/i16/i32 参数加 signext/zeroext 属性）：
  // 统一寄存器模型下 i8/i16/i32 值以 i64 承载，扩展 = 左移再算术/逻辑右移。
  case ISD::SIGN_EXTEND_INREG: {
    MVT ResVT = N->getSimpleValueType(0);
    auto *VTSD = dyn_cast<VTSDNode>(N->getOperand(1));
    if (!VTSD || ResVT != MVT::i64)
      Fail("SIGN_EXTEND_INREG shape");
    unsigned Bits = VTSD->getVT().getSizeInBits();
    if (Bits >= 64)
      Fail("SIGN_EXTEND_INREG bits");
    SDValue Src = N->getOperand(0);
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
  // 显式截断（C 的 (int)/(short)/(char) 转换）：保留低 Bits 位并零扩展。
  case ISD::TRUNCATE: {
    MVT ResVT = N->getSimpleValueType(0);
    if (!ResVT.isInteger() || ResVT != MVT::i64)
      Fail("TRUNCATE result type");
    unsigned Bits = ResVT.getSizeInBits();
    if (Bits >= 64)
      Fail("TRUNCATE bits");
    SDValue Src = N->getOperand(0);
    if (Bits == 8) {
      ReplaceNode(N, CurDAG->getMachineNode(RM::ZEXT_B, DL, MVT::i64, Src));
      return;
    }
    if (Bits == 16) {
      ReplaceNode(N, CurDAG->getMachineNode(RM::ZEXT_H, DL, MVT::i64, Src));
      return;
    }
    unsigned Sh = 64 - Bits;
    SDValue S1[] = {Src, CurDAG->getTargetConstant(Sh, DL, MVT::i64)};
    SDValue Shifted = SDValue(CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64, S1), 0);
    SDValue S2[] = {Shifted, CurDAG->getTargetConstant(Sh, DL, MVT::i64)};
    ReplaceNode(N, CurDAG->getMachineNode(RM::SRLI, DL, MVT::i64, S2));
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
    // 优化：AND x, (1<<N)-1 是零扩展低 N 位（i8/i16/i32 的 zext 被 legalizer
    // 展开成这种掩码）。用 SLLI+SRLI 两条移位实现，避免为 0xFFFFFFFF 这类
    // 掩码物化 10~20 条指令（这是 i32 代码指令数偏多的主因之一）。
    if (N->getOpcode() == ISD::AND) {
      SDValue L = N->getOperand(0), R = N->getOperand(1);
      auto *C = dyn_cast<ConstantSDNode>(R);
      if (!C) {
        if ((C = dyn_cast<ConstantSDNode>(L)))
          std::swap(L, R);
      }
      if (C) {
        uint64_t M = C->getZExtValue();
        if (M != 0 && M != ~0ULL && (M & (M + 1)) == 0) {
          unsigned Nbits = 64 - llvm::countl_zero(M);
          if (Nbits >= 1 && Nbits < 64) {
            if (Nbits == 8) {
              ReplaceNode(
                  N, CurDAG->getMachineNode(RM::ZEXT_B, DL, MVT::i64, L));
              return;
            }
            if (Nbits == 16) {
              ReplaceNode(
                  N, CurDAG->getMachineNode(RM::ZEXT_H, DL, MVT::i64, L));
              return;
            }
            unsigned Sh = 64 - Nbits;
            SDValue Shamt = CurDAG->getTargetConstant(Sh, DL, MVT::i64);
            SDValue T = SDValue(
                CurDAG->getMachineNode(RM::SLLI, DL, MVT::i64, {L, Shamt}), 0);
            SDValue Z = SDValue(
                CurDAG->getMachineNode(RM::SRLI, DL, MVT::i64, {T, Shamt}), 0);
            ReplaceNode(N, Z.getNode());
            return;
          }
        }
      }
    }
    // 用零寄存器 r63 代替常量 0 操作数：省掉专门的零物化指令
    // （例如 0 - x 直接变成 sub rd, r63, x，而不是先 li 一个 0）。
    auto SubstituteZeroReg = [&](SDValue V) -> SDValue {
      auto *C = dyn_cast<ConstantSDNode>(V);
      if (C && C->isZero())
        return CurDAG->getRegister(RM::R63, MVT::i64);
      return V;
    };
    SDValue Op0 = SubstituteZeroReg(N->getOperand(0));
    SDValue Op1 = SubstituteZeroReg(N->getOperand(1));
    // 移位量是常量时用立即数移位（SLLI/SRLI/SRAI），不要先物化一个寄存器
    // 再用寄存器版移位——这是核心循环里很常见的两条指令变三条的浪费。
    // i64 移位语义按 63 取模，与 ISA 的 SLLI/SRLI/SRAI 一致。
    if (N->getOpcode() == ISD::SHL || N->getOpcode() == ISD::SRL ||
        N->getOpcode() == ISD::SRA) {
      if (auto *C = dyn_cast<ConstantSDNode>(N->getOperand(1))) {
        uint64_t Amt = C->getZExtValue() & 63;
        unsigned IOp = N->getOpcode() == ISD::SHL   ? RM::SLLI
                       : N->getOpcode() == ISD::SRL ? RM::SRLI
                                                    : RM::SRAI;
        SDValue Ops[] = {Op0, CurDAG->getTargetConstant(Amt, DL, MVT::i64)};
        ReplaceNode(N, CurDAG->getMachineNode(IOp, DL, MVT::i64, Ops));
        return;
      }
    }
    unsigned Opc = 0;
    switch (N->getOpcode()) {
    case ISD::ADD: Opc = RM::ADD; break;
    case ISD::SUB: Opc = RM::SUB; break;
    case ISD::AND: Opc = RM::AND; break;
    case ISD::OR:  Opc = RM::OR; break;
    case ISD::XOR: Opc = RM::XOR; break;
    case ISD::MUL: Opc = RM::MUL; break;
    case ISD::SHL: Opc = RM::SLL; break;
    case ISD::SRA: Opc = RM::SRA; break;
    case ISD::SRL: Opc = RM::SRL; break;
    }
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1)};
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::i64, Ops));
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
  case ISD::CONDCODE:
  case ISD::RegisterMask:
  case ISD::CopyFromReg:
  case ISD::CopyToReg:
  case ISD::EntryToken:
  case ISD::BasicBlock:
  case ISD::TargetConstant:
  case ISD::TargetGlobalAddress:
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
  // C11 atomic RMW（i64）：直接选择到 ISA 的 AMO 指令。
  // 节点形式：{chain, ptr, val} -> {value, chain}；AMO 指令操作数顺序是 (val, ptr)。
  case ISD::ATOMIC_LOAD_ADD:
  case ISD::ATOMIC_LOAD_AND:
  case ISD::ATOMIC_LOAD_OR:
  case ISD::ATOMIC_LOAD_XOR:
  case ISD::ATOMIC_LOAD_MAX:
  case ISD::ATOMIC_LOAD_MIN:
  case ISD::ATOMIC_LOAD_UMAX:
  case ISD::ATOMIC_LOAD_UMIN:
  case ISD::ATOMIC_SWAP: {
    unsigned Opc = 0;
    switch (N->getOpcode()) {
    case ISD::ATOMIC_LOAD_ADD: Opc = RM::AMOADD_D; break;
    case ISD::ATOMIC_LOAD_AND: Opc = RM::AMOAND_D; break;
    case ISD::ATOMIC_LOAD_OR: Opc = RM::AMOOR_D; break;
    case ISD::ATOMIC_LOAD_XOR: Opc = RM::AMOXOR_D; break;
    case ISD::ATOMIC_LOAD_MAX: Opc = RM::AMOMAX_D; break;
    case ISD::ATOMIC_LOAD_MIN: Opc = RM::AMOMIN_D; break;
    case ISD::ATOMIC_LOAD_UMAX: Opc = RM::AMOMAXU_D; break;
    case ISD::ATOMIC_LOAD_UMIN: Opc = RM::AMOMINU_D; break;
    case ISD::ATOMIC_SWAP: Opc = RM::AMOSWAP_D; break;
    }
    SDValue Chain = N->getOperand(0);
    SDValue Ptr = N->getOperand(1);
    SDValue Val = N->getOperand(2);
    SDValue Ops[] = {Val, Ptr, Chain};
    SDNode *AMO =
        CurDAG->getMachineNode(Opc, DL, {MVT::i64, MVT::Other}, Ops);
    ReplaceNode(N, AMO);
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
    unsigned Opc;
    if (MemVT == MVT::i64 || MemVT == MVT::f64) Opc = RM::LD;
    else if (MemVT == MVT::i32)
      // i32 loads are promoted to i64; a sign-extending load (e.g. sext of an
      // int read back through a va_list slot) needs LW, everything else LWU.
      Opc = LN->getExtensionType() == ISD::SEXTLOAD ? RM::LW : RM::LWU;
    else if (MemVT == MVT::f32) Opc = RM::LWU;
    else if (MemVT == MVT::i16)
      Opc = LN->getExtensionType() == ISD::SEXTLOAD ? RM::LH : RM::LHU;
    else if (MemVT == MVT::i8)
      Opc = LN->getExtensionType() == ISD::SEXTLOAD ? RM::LB : RM::LBU;
    else break;
    int64_t NodeOff = 0;
    if (auto *C = dyn_cast<ConstantSDNode>(N->getOperand(2)))
      NodeOff = C->getSExtValue();
    SDValue FoldedBase;
    int64_t ImmOff;
    FoldMemAddress(N->getOperand(1), NodeOff, FoldedBase, ImmOff);
    SDValue Base, Off;
    MaterializeMemOperands(FoldedBase, ImmOff,
                           (unsigned)(MemVT.getSizeInBits() / 8), Base, Off);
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
    else break;
    int64_t NodeOff = 0;
    if (auto *C = dyn_cast<ConstantSDNode>(N->getOperand(3)))
      NodeOff = C->getSExtValue();
    SDValue FoldedBase;
    int64_t ImmOff;
    FoldMemAddress(N->getOperand(2), NodeOff, FoldedBase, ImmOff);
    SDValue Base, Off;
    MaterializeMemOperands(FoldedBase, ImmOff,
                           (unsigned)(MemVT.getSizeInBits() / 8), Base, Off);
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
    // (trueVal, falseVal, cond) -> CSEL_CG；AsmPrinter 再展开成 mv+csel。
    SDValue Ops[] = {N->getOperand(0), N->getOperand(1), N->getOperand(2)};
    ReplaceNode(N, CurDAG->getMachineNode(RM::CSEL_CG, DL, MVT::i64, Ops));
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
    ReplaceNode(N, CurDAG->getMachineNode(RM::RET, DL, MVT::Other, N->getOperand(0)));
    return;
  }
  default:
    errs() << "RM ISel: cannot select node ";
    N->print(errs(), CurDAG);
    errs() << "\n";
    report_fatal_error("RM ISel: cannot select node");
  }
}

FunctionPass *llvm::createRMISelDag(RMTargetMachine &TM, CodeGenOptLevel OptLevel) {
  return new RMDAGToDAGISelLegacy(TM, OptLevel);
}