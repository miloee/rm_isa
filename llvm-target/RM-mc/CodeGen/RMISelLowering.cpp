//===- RMISelLowering.cpp - RM DAG Lowering ---------------*- C++ -*-===//
#include "RMISelLowering.h"
#include "RMMachineFunctionInfo.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/IR/GlobalValue.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

// 比较/分支的常量 0 操作数改用编译器零寄存器 r63：RM 的分支和比较指令都只有
// 寄存器形式，没有立即数形式；不替换的话每处都要先执行一条 addi rd, r63, 0
// 物化零（循环里这条指令会被反复执行，是动态指令数的主要浪费之一）。
static SDValue useZeroReg(SDValue V, SelectionDAG &DAG) {
  if (auto *C = dyn_cast<ConstantSDNode>(V))
    if (C->isZero())
      return DAG.getRegister(RM::R63, V.getValueType());
  return V;
}

// LLVM 23.1.7 gates -gen-callingconv behind GET_CALLING_CONV_IMPL; older
// snapshots ignore the extra macro, so define both for source compatibility.
#define GET_CALLING_CONV
#define GET_CALLING_CONV_IMPL
#include "RMGenCallingConv.inc"

#define GET_SDNODE_INFO
#include "RMGenSDNodeInfo.inc"

// CC_RM 的参数寄存器 r21..r28（顺序与 RMCallingConv.td 一致）。
// 返回/参数寄存器个数（r21..r28）。
static const unsigned NumReturnRegs = 8;
static const MCPhysReg RMArgRegs[] = {RM::R21, RM::R22, RM::R23, RM::R24,
                                      RM::R25, RM::R26, RM::R27, RM::R28};
static constexpr unsigned NumRMArgRegs = 8;

RMTargetLowering::RMTargetLowering(const TargetMachine &TM,
                                   const RMSubtarget &STI)
    : TargetLowering(TM, STI) {
  addRegisterClass(MVT::i64, &RM::GPRRegClass);
  // i32 是合法类型（i8/i16 提升到 i32）。统一寄存器模型下的不变量：
  //   **寄存器里的 i32 值恒为符号扩展形态**（高 32 位 = bit31）。
  // 32 位运算因此可以直接用 W 指令（addw/subw/mulw/sllw/srlw/sraw/divw/...），
  // i32<->i64 边界上的 slli/srli 对随之消失；i32->i64 的符号扩展变成零指令。
  addRegisterClass(MVT::i32, &RM::GPRRegClass);
  addRegisterClass(MVT::f64, &RM::GPRRegClass);
  addRegisterClass(MVT::f32, &RM::GPRRegClass);
  addRegisterClass(MVT::f16, &RM::GPRRegClass);
  addRegisterClass(MVT::bf16, &RM::GPRRegClass);

  // 基础 ALU 合法
  for (unsigned Op : {ISD::ADD, ISD::SUB, ISD::AND, ISD::OR, ISD::XOR,
                      ISD::MUL, ISD::SHL, ISD::SRA, ISD::SRL})
    setOperationAction(Op, MVT::i64, Legal);

  // i32 的 32 位 ALU：选择到 W 形式（寄存器版）或 64 位等价形式（and/or/xor）。
  for (unsigned Op : {ISD::ADD, ISD::SUB, ISD::AND, ISD::OR, ISD::XOR,
                      ISD::MUL, ISD::SHL, ISD::SRA, ISD::SRL,
                      ISD::SDIV, ISD::UDIV, ISD::SREM, ISD::UREM,
                      ISD::CTLZ, ISD::CTTZ, ISD::CTPOP})
    setOperationAction(Op, MVT::i32, Legal);
  // ISA 里没有 32 位版本、且不适合在 DAG 里手写选择的运算：交给通用展开。
  for (unsigned Op : {ISD::BSWAP, ISD::ROTL, ISD::ROTR, ISD::MULHU,
                      ISD::MULHS})
    setOperationAction(Op, MVT::i32, Expand);
  // 64 位乘法的"高低两半"：ISA 有 mulh/mulhsu/mulhu，把 *_LOHI 标成合法，
  // 这样 UMULO/SMULO（以及 i128 乘法的合法化）会展开成两条已知指令，而不是
  // 生成一个 RM 选不出来的 i64,i64 = umul_lohi 节点
  // （Embench aha-mont64 就撞在这里：RM ISel: cannot select node umul_lohi）。
  setOperationAction(ISD::UMUL_LOHI, MVT::i64, Expand);
  setOperationAction(ISD::SMUL_LOHI, MVT::i64, Expand);
  // 条件选择/比较分支：i32 与 i64 走同一套自定义下降。
  setOperationAction(ISD::SELECT, MVT::i32, Custom);
  setOperationAction(ISD::SELECT_CC, MVT::i32, Custom);
  setOperationAction(ISD::BR_CC, MVT::i32, Custom);

  // M3: FP ops legal on the unified GPR register class (f64/f32 legal types).
  for (MVT VT : {MVT::f64, MVT::f32, MVT::f16, MVT::bf16}) {
    for (unsigned Op : {ISD::FADD, ISD::FSUB, ISD::FMUL, ISD::FDIV, ISD::FSQRT,
                        ISD::FMINNUM, ISD::FMAXNUM, ISD::FABS, ISD::FNEG,
                        ISD::FCOPYSIGN, ISD::SETCC})
      setOperationAction(Op, VT, Legal);
  }
  for (MVT VT : {MVT::f16, MVT::bf16}) {
    setOperationAction(ISD::FMA, VT, Expand);
    setOperationAction(ISD::FMULADD, VT, Expand);
  }
  // f32/f64 的 fma 直接选到 fmadd.*（ISA 本来就有）。两地址累加形式由
  // FMADD_CG_* 伪指令的 Constraints 处理：TwoAddress 插的 COPY 通常被合并掉，
  // 于是 RV64GC 能生成的 fmadd 我们也生成，不再退化成 fmul+fadd。
  // FMULADD（llvm.fmuladd）语义允许融合，同样走 FMA。
  for (MVT VT : {MVT::f64, MVT::f32}) {
    setOperationAction(ISD::FMA, VT, Legal);
    setOperationAction(ISD::FMULADD, VT, Legal);
  }
  for (MVT VT : {MVT::f32, MVT::f64})
    setOperationAction(ISD::FP_EXTEND, VT, Legal);
  for (MVT VT : {MVT::f32, MVT::f64})
    setOperationAction(ISD::FP_ROUND, VT, Legal);
  // 不要生成"扩展载入 / 截断存储"形式的 FP 访存：
  //   fpext (load f32) -> extload f32->f64
  //   fptrunc (store f64) -> truncstore f64->f32
  // RM 的 lw/sw 只是搬 32 位位型，不做类型转换，这两种形式一旦出现就会把
  // f32 的位当成 f64 用（TACLe lms 因此返回 INT_MAX）。RV64 后端同样把
  // 它们保持成 Expand，于是生成 flw + fcvt.d.s / fcvt.s.d + fsw。
  setLoadExtAction(ISD::EXTLOAD, MVT::f64, MVT::f32, Expand);
  setLoadExtAction(ISD::EXTLOAD, MVT::f64, MVT::f16, Expand);
  setLoadExtAction(ISD::EXTLOAD, MVT::f64, MVT::bf16, Expand);
  setLoadExtAction(ISD::EXTLOAD, MVT::f32, MVT::f16, Expand);
  setLoadExtAction(ISD::EXTLOAD, MVT::f32, MVT::bf16, Expand);
  // setTruncStoreAction(值类型, 内存类型)：f64 值写进 f32 内存必须先 fcvt.s.d。
  setTruncStoreAction(MVT::f64, MVT::f32, Expand);
  setTruncStoreAction(MVT::f64, MVT::f16, Expand);
  setTruncStoreAction(MVT::f64, MVT::bf16, Expand);
  setTruncStoreAction(MVT::f32, MVT::f16, Expand);
  setTruncStoreAction(MVT::f32, MVT::bf16, Expand);
  setBooleanContents(ZeroOrOneBooleanContent);
  setBooleanVectorContents(ZeroOrOneBooleanContent);

  // 跳转表的最小表项数从默认 4 提高到 8。
  // RM 上一次间接跳转（switch 分派）的代价是：边界检查 2 条 + 下标缩放 2~3 条 +
  // 表基址物化 4 条（auipc+3xaddi）+ 取表项 1 + 相加 1 + jalr 1 ≈ 11 条；
  // 而小 switch 的比较链平均只要 2~4 条比较。Dhrystone 的 Proc_6（5 个 case、
  // 集中在 0..4）因此每调用一次多花 ~6 条指令（300 次调用 = 1800 条动态）。
  // 表项少于 8 个时比较链几乎总是更便宜。
  setMinimumJumpTableEntries(8);

  // C11 atomics：ISA 有 AMO（amo*.w/.d）、cas.w/cas.d 与 fence，没有 LR/SC。
  // 现状：i64 atomicrmw 在选择器里直接用 AMO_D；i32 atomicrmw 与 cmpxchg 仍由
  // AtomicExpand 按 NotAtomic 展开（单核正确、多核不安全）。见
  // docs/RM-ABI-对比评审.md §原子性。
  setMaxAtomicSizeInBitsSupported(64);
  setMinCmpXchgSizeInBits(32);

  setOperationAction(ISD::BR_CC, MVT::i64, Custom);
  // 浮点比较分支：也走自定义下降（先 SETCC 得到 0/1，再做整数 !=0 分支）。
  for (MVT VT : {MVT::f64, MVT::f32, MVT::f16, MVT::bf16})
    setOperationAction(ISD::BR_CC, VT, Custom);
  // 跳转表已实现（.rodata 8 字节绝对地址表 + BR_JT/BRIND），使用默认阈值。
  // 条件选择：自定义下降。SELECT_CC -> SETCC + SELECT；SELECT 用无分支的
  // 位掩码序列（统一寄存器文件下整数和浮点位型都适用）：
  //   mask = 0 - cond ; result = fv ^ ((tv ^ fv) & mask)
  // 不用 CSEL（其条件寄存器只有 r0-r15，寄存器分配约束复杂）。
  setOperationAction(ISD::SELECT, MVT::i64, Custom);
  setOperationAction(ISD::SELECT_CC, MVT::i64, Custom);
  // 变长 alloca（VLA / musl 的 execl 系、getcwd、res_msend 都用）。
  // RM 没有专用的栈调整指令序列，但合法化器的 ExpandDYNAMIC_STACKALLOC 会
  // 生成 "sp = sp - align(size)" + CopyToReg(sp)，正好对上 ADDI/SUB。
  // 之前没设这条动作，节点保持 Legal 直接进选择器，于是 "cannot select node
  // dynamic_stackalloc" —— musl 有 7 个文件卡在这里。
  setOperationAction(ISD::DYNAMIC_STACKALLOC, MVT::i64, Expand);
  // 栈指针登记 + STACKSAVE/STACKRESTORE 展开：合法化器据此把
  // stacksave/stackrestore 变成"读/写 sp"的 CopyFromReg/CopyToReg。
  // 变长 alloca 的代码（musl execl 系、getcwd、res_msend）反过来也要用到。
  setStackPointerRegisterToSaveRestore(RM::R18);
  setOperationAction({ISD::STACKSAVE, ISD::STACKRESTORE}, MVT::Other, Expand);
  for (MVT VT : {MVT::f64, MVT::f32, MVT::f16, MVT::bf16}) {
    setOperationAction(ISD::SELECT, VT, Custom);
    setOperationAction(ISD::SELECT_CC, VT, Custom);
  }
  // C 的 && / || / 布尔值分支会生成 BRCOND（条件为 i1 值）；
  // 统一改写成 "cond != 0" 的 BR_CC。
  setOperationAction(ISD::BRCOND, MVT::Other, Custom);
  // M4: symbol addresses are materialised by a fixed auipc + 3 x addi
  // sequence (RMISD::ADDR -> LA_CG).
  setOperationAction(ISD::GlobalAddress, MVT::i64, Custom);
  // TLS：local-exec/initial-exec 静态模型走 RMISD::TLS_ADDR（tp + TPREL）；
  // global-dynamic 暂不支持（需要 __tls_get_addr 与动态链接）。
  setOperationAction(ISD::GlobalTLSAddress, MVT::i64, Custom);

  // M6: variadic function support (printf style).  Both are custom because the
  // RM va_list is a plain "void *cursor" (clang's builtin va_list for the
  // RISC-V-flavoured IR we feed in) and the argument save area layout is RM
  // specific.  VAEND needs no work and is left to Expand (chain passthrough).
  setOperationAction(ISD::VASTART, MVT::Other, Custom);
  setOperationAction(ISD::VAARG, MVT::Other, Custom);
  // va_end is a no-op and va_copy is not needed by the M6 tests: let the
  // generic expander drop / diagnose them instead of selecting them.
  setOperationAction(ISD::VAEND, MVT::Other, Expand);
  setOperationAction(ISD::VACOPY, MVT::Other, Expand);

  // 目标 combine：消掉 i8/i16 的 zext 掩码 (and X, 2^N-1)。合法化会把
  // zext i8->i32 变成这种掩码；RM 的 lbu/lhu（选择器对 anyext 载入也选它们）
  // 已经把结果零扩展，所以只要操作数的每条来源都已知零扩展就能整条删掉。
  setTargetDAGCombine(ISD::AND);

  computeRegisterProperties(STI.getRegisterInfo());
}

// RM 的 lbu/lhu 把结果零扩展到 64 位；选择器对 i8/i16 的 anyext(EXTLOAD)
// 也选 lbu/lhu（与 RISC-V 后端的 "prefer unsigned" 一致），因此一个 i8/i16
// 载入在寄存器里恒为 0..255 / 0..65535。据此可以证明某些值的高位为零，
// 从而删掉合法化生成的 zext 掩码 (and X, 2^N-1)。
bool llvm::rmIsKnownZeroExtended(SDValue V, unsigned Bits, unsigned Depth) {
  if (Depth > 8)
    return false;
  if (auto *C = dyn_cast<ConstantSDNode>(V))
    return C->getAPIntValue().getActiveBits() <= Bits;
  switch (V.getOpcode()) {
  case ISD::AND: {
    auto *C = dyn_cast<ConstantSDNode>(V.getOperand(1));
    if (!C)
      C = dyn_cast<ConstantSDNode>(V.getOperand(0));
    if (C) {
      APInt M = C->getAPIntValue();
      if (M.getActiveBits() <= Bits && M.isMask())
        return true;
    }
    // 与任意值相与只会清位：有一侧已知 < 2^Bits 就够。
    return rmIsKnownZeroExtended(V.getOperand(0), Bits, Depth + 1) ||
           rmIsKnownZeroExtended(V.getOperand(1), Bits, Depth + 1);
  }
  case ISD::XOR:
  case ISD::OR:
    // 两侧都 < 2^Bits 时按位运算的高位仍然全零。
    return rmIsKnownZeroExtended(V.getOperand(0), Bits, Depth + 1) &&
           rmIsKnownZeroExtended(V.getOperand(1), Bits, Depth + 1);
  case ISD::SRL: {
    // i32 的逻辑右移结果最高位为零，寄存器里就是零扩展形态：
    // (u32)X >> Sh < 2^(32-Sh)。（i64 不做此推理，Bits 语义以 32 位为准。）
    if (V.getValueType() != MVT::i32)
      return false;
    auto *C = dyn_cast<ConstantSDNode>(V.getOperand(1));
    if (!C)
      return false;
    unsigned Sh = C->getZExtValue();
    return Sh >= 1 && Sh <= 31 && 32 - Sh <= Bits;
  }
  case ISD::SETCC:
    return 1 <= Bits;
  case ISD::ZERO_EXTEND:
    return V.getOperand(0).getValueType().getSizeInBits() <= Bits;
  case ISD::AssertZext: {
    auto *VTSD = dyn_cast<VTSDNode>(V.getOperand(1));
    return VTSD && VTSD->getVT().getSizeInBits() <= Bits;
  }
  case ISD::LOAD: {
    auto *LN = cast<LoadSDNode>(V);
    if (LN->getMemoryVT().getSizeInBits() > Bits)
      return false;
    // EXTLOAD 的高位形式上未定义，但 RM 选择器固定选 lbu/lhu（零扩展），
    // 所以运行时的值就是零扩展的。
    return LN->getExtensionType() == ISD::ZEXTLOAD ||
           LN->getExtensionType() == ISD::EXTLOAD;
  }
  case ISD::SELECT:
    return rmIsKnownZeroExtended(V.getOperand(1), Bits, Depth + 1) &&
           rmIsKnownZeroExtended(V.getOperand(2), Bits, Depth + 1);
  default:
    return false;
  }
}

SDValue RMTargetLowering::PerformDAGCombine(SDNode *N,
                                            DAGCombinerInfo &DCI) const {
  SelectionDAG &DAG = DCI.DAG;
  if (N->getOpcode() == ISD::AND && N->getValueType(0).isInteger() &&
      N->getValueType(0).getSizeInBits() <= 32) {
    auto *C = dyn_cast<ConstantSDNode>(N->getOperand(1));
    SDValue X = N->getOperand(0);
    if (!C) {
      C = dyn_cast<ConstantSDNode>(N->getOperand(0));
      X = N->getOperand(1);
    }
    if (C) {
      const APInt &M = C->getAPIntValue();
      if (M.isMask() && M.getActiveBits() <= 32 &&
          rmIsKnownZeroExtended(X, M.getActiveBits()))
        return X;
    }
  }
  return SDValue();
}

SDValue RMTargetLowering::LowerOperation(SDValue Op, SelectionDAG &DAG) const {
  SDLoc DL(Op);
  switch (Op.getOpcode()) {
  case ISD::SELECT_CC: {
    SDValue LHS = Op.getOperand(0), RHS = Op.getOperand(1);
    SDValue TV = Op.getOperand(2), FV = Op.getOperand(3);
    ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(4))->get();
    SDValue Cmp = DAG.getSetCC(DL, MVT::i64, useZeroReg(LHS, DAG),
                               useZeroReg(RHS, DAG), CC);
    return DAG.getNode(ISD::SELECT, DL, Op.getValueType(), Cmp, TV, FV);
  }
  case ISD::SELECT: {
    SDValue Cond = Op.getOperand(0);
    EVT VT = Op.getValueType();
    if (Cond.getValueType() != MVT::i64)
      Cond = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, Cond);
    SDValue TV = Op.getOperand(1), FV = Op.getOperand(2);
    // i32 值也直接走 csel：两个候选值都是符号扩展形态，选出来仍是符号扩展形态。
    //
    // 注意：f32 不能像 f64 那样 bitcast 到 i64 再选择——BITCAST 只允许同宽转换，
    // f32->i64 是非法位转换，会让 DAG 里出现宽度不一致的节点，最终在
    // InstrEmitter::constrainRegClass 里崩溃（Mälardalen sqrt / lms 就是这么挂的）。
    // GPR 寄存器类本来就同时承载 f32/f64，csel 只是"搬寄存器内容"，所以直接
    // 用原类型做 CSEL 即可，不需要任何位转换。
    EVT OpVT = VT;
    if (!VT.isFloatingPoint()) {
      // 候选值是常量 0 时直接用零寄存器，省掉一次零物化。
      TV = useZeroReg(TV, DAG);
      FV = useZeroReg(FV, DAG);
    }
    // 用 ISA 的 csel 做条件执行：一条 csel，无分支（旧实现是 4 条位掩码序列）。
    // 条件操作数类是 CReg(r0-r15)，InstrEmitter 按需插 COPY，RA 再把它折叠
    // 进比较指令的目的寄存器——于是不同条件落到不同的 cN，而不是全挤 r15。
    // 条件值恒为 0/1（来自 SETCC 或 i1 截断），因此 csel 只看 bit0 是安全的。
    return DAG.getNode(RMISD::CSEL, DL, OpVT, TV, FV, Cond);
  }
  case ISD::BRCOND: {
    SDValue Chain = Op.getOperand(0);
    SDValue Cond = Op.getOperand(1);
    SDValue BB = Op.getOperand(2);
    // i32 条件值是符号扩展形态：与零比较 != 0 在 32 位值域上等价，
    // 不需要先 zext 到 i64（那要两条移位指令）。
    if (Cond.getValueType() != MVT::i64 && Cond.getValueType() != MVT::i32)
      Cond = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, Cond);
    SDValue Zero = DAG.getRegister(RM::R63, MVT::i64);
    return DAG.getNode(RMISD::BR_CC, DL, MVT::Other, Chain, Cond, Zero,
                       DAG.getTargetConstant(ISD::SETNE, DL, MVT::i64), BB);
  }
  case ISD::BR_CC: {
    EVT CmpVT = Op.getOperand(2).getValueType();
    if (CmpVT.isFloatingPoint()) {
      // br_cc(chain, lhs, rhs, cc, bb) 的布局与整数相同：condcode 在 Op(1)
      SDValue Chain = Op.getOperand(0);
      SDValue LHS = Op.getOperand(2), RHS = Op.getOperand(3);
      SDValue BB = Op.getOperand(4);
      ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(1))->get();
      SDValue Cmp = DAG.getSetCC(DL, MVT::i64, LHS, RHS, CC);
      SDValue Zero = DAG.getRegister(RM::R63, MVT::i64);
      return DAG.getNode(RMISD::BR_CC, DL, MVT::Other, Chain, Cmp, Zero,
                         DAG.getTargetConstant(ISD::SETNE, DL, MVT::i64), BB);
    }
    ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(1))->get();
    SDValue LHS = Op.getOperand(2), RHS = Op.getOperand(3);
    // 分支没有"立即数比较"形式，比较对象必须先物化到寄存器。SelectionDAG 会把
    // x > 0 规范成 x >= 1（x < 0 规范成 x <= -1），于是每轮都要物化一个 1/0/-1。
    // 用整数恒等式把 ±1 的边界常量折回 0，之后就能直接用编译器零寄存器 r63：
    //   x >= 1  <=>  x > 0      x > -1  <=>  x >= 0
    //   x <= -1 <=>  x < 0      x < 1   <=>  x <= 0
    // （无符号的同理：x >=u 1 <=> x >u 0。）
    auto IsConst = [](SDValue V, int64_t C) {
      if (auto *CN = dyn_cast<ConstantSDNode>(V))
        return CN->getSExtValue() == C;
      return false;
    };
    if (IsConst(RHS, 1)) {
      if (CC == ISD::SETGE) { CC = ISD::SETGT; RHS = DAG.getConstant(0, DL, RHS.getValueType()); }
      else if (CC == ISD::SETLT) { CC = ISD::SETLE; RHS = DAG.getConstant(0, DL, RHS.getValueType()); }
      else if (CC == ISD::SETUGE) { CC = ISD::SETUGT; RHS = DAG.getConstant(0, DL, RHS.getValueType()); }
    } else if (IsConst(RHS, -1)) {
      if (CC == ISD::SETGT) { CC = ISD::SETGE; RHS = DAG.getConstant(0, DL, RHS.getValueType()); }
      else if (CC == ISD::SETLE) { CC = ISD::SETLT; RHS = DAG.getConstant(0, DL, RHS.getValueType()); }
    }
    return DAG.getNode(RMISD::BR_CC, DL, MVT::Other, Op.getOperand(0),
                       useZeroReg(LHS, DAG), useZeroReg(RHS, DAG),
                       DAG.getTargetConstant(CC, DL, MVT::i64),
                       Op.getOperand(4));
  }
  case ISD::GlobalAddress: {
    const GlobalAddressSDNode *GA = cast<GlobalAddressSDNode>(Op);
    EVT PtrVT = getPointerTy(DAG.getDataLayout());
    // PIC + 可抢占符号：不能直接用 PC 相对地址（可执行文件/DSO 里符号可能被
    // 别的定义抢占），要走 GOT：GOT 槽地址由 auipc+addi 物化（R_RM_GOT_PCREL），
    // 再 ld 一次取出真正的地址。非 PIC 或 DSO-local（hidden/本地）符号仍走
    // PC 相对，省一条 load。
    const GlobalValue *GV = GA->getGlobal();
    bool IsPIC = getTargetMachine().getRelocationModel() == Reloc::PIC_;
    if (IsPIC && !GV->isDSOLocal()) {
      SDValue TGA = DAG.getTargetGlobalAddress(GV, DL, PtrVT, 0);
      SDValue Slot = DAG.getNode(RMISD::GOT_ADDR, DL, PtrVT, TGA);
      SDValue Ptr = DAG.getLoad(PtrVT, DL, DAG.getEntryNode(), Slot,
                                MachinePointerInfo(), Align(8));
      if (GA->getOffset() == 0)
        return Ptr;
      return DAG.getNode(ISD::ADD, DL, PtrVT, Ptr,
                         DAG.getConstant(GA->getOffset(), DL, PtrVT));
    }
    // 偏移拆出来：基址物化（auipc+3×addi，四条指令）只依赖符号本身，
    // 于是同一基本块里对同一全局的多次访问可以共享一次 LA_CG；偏移作为
    // 普通常量加法，随后由 FoldMemAddress 折进 load/store 的缩放立即数。
    // GlobalMerge 把多个全局合成一个结构体之后，这一步是必需的，否则每个
    // 字段访问仍然各自物化一遍基址。
    SDValue TGA = DAG.getTargetGlobalAddress(GA->getGlobal(), DL, PtrVT, 0);
    SDValue Base = DAG.getNode(RMISD::ADDR, DL, PtrVT, TGA);
    if (GA->getOffset() == 0)
      return Base;
    SDValue Off = DAG.getConstant(GA->getOffset(), DL, PtrVT);
    return DAG.getNode(ISD::ADD, DL, PtrVT, Base, Off);
  }
  case ISD::GlobalTLSAddress:
    return LowerGlobalTLSAddress(Op, DAG);
  case ISD::VASTART:
    return LowerVASTART(Op, DAG);
  case ISD::VAARG:
    return LowerVAARG(Op, DAG);
  default:
    return SDValue();
  }
}

std::pair<unsigned, const TargetRegisterClass *>
RMTargetLowering::getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                                               StringRef Constraint,
                                               MVT VT) const {
  // 统一寄存器文件：整数与全部标量浮点都在 GPR 里，所以 "r" 一律映射到
  // GPR 寄存器类（保留寄存器 r17/r53/r63 由分配器自动避开）。
  // 不映射的话后端拿不到可用寄存器，clang 会报
  //   "could not allocate output register for constraint 'r'"
  // （musl 的 __libc_start_main 用 __asm__("" : "+r"(stage2)) 做编译器屏障。）
  if (Constraint.size() == 1 && Constraint[0] == 'r')
    return std::make_pair(0U, &RM::GPRRegClass);
  return TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
}

bool RMTargetLowering::isLegalAddressingMode(const DataLayout &DL,
                                               const AddrMode &AM, Type *Ty,
                                               unsigned AS,
                                               Instruction *I) const {
  // 建模与 RISCVTargetLowering::isLegalAddressingMode 保持一致。
  //
  // 为什么必须一致：LSR 的公式搜索空间完全由这个钩子决定。RM 早先的版本比
  // RISC-V 更严（要求必须有基址寄存器、立即数按访问宽度缩放判定），于是大量
  // "本可以整体折进一条访存"的公式被判不合法，LSR 只好为每个 use 枚举更多
  // base/scale 组合去凑，在 Embench slre 这种 61 个基本块、40 个 phi 的函数
  // 上直接爆炸：同一份 IR，RV64 后端 0.01s，RM 42-95s。
  //
  // 两处具体差异（都改掉之后 slre 立刻回到 0.01s，且全部基准的静态指令数
  // 逐模块完全不变——访问模式本来就都能装进真正的访存立即数）：
  //
  //   1) 不强制 HasBaseReg。RM 有软件零寄存器 r63，ld rd, imm(r63) 就是一条
  //      合法的绝对地址访存，所以"纯立即数"寻址对 RM 也是免费的。
  //   2) 立即数用 isInt<12>(BaseOffs) 判定，不按访问宽度缩放。memimm 确实按
  //      宽度缩放（lb x1 / lh x2 / lw x4 / ld x8），但 LSR 查询的 BaseOffs
  //      已经是字节偏移；按宽度放大上界只会让这个钩子对不同 Size 给出不一致
  //      的答案，反而扩大搜索空间。真正能不能装下由选择器的
  //      FoldMemAddress/MaterializeMemOperands 判断（那里用 [-2048*Size,
  //      2047*Size]）。
  if (AM.BaseGV)
    return false;
  // 不支持可伸缩偏移（向量）。
  if (AM.ScalableOffset)
    return false;
  if (!isInt<12>(AM.BaseOffs))
    return false;
  switch (AM.Scale) {
  case 0: // "r+i" 或 "i"
    break;
  case 1:
    // 没有基址寄存器时 "r*1" 就是纯索引；有基址时 "r+r"/"r+r+i" 需要额外
    // 一条 add（RM 的索引访存 lbx/lhx/lwx/ldx 只在地址正好是 base+index、
    // 且没有常量偏移时才被选中）。
    if (!AM.HasBaseReg)
      break;
    return false;
  default:
    return false;
  }
  return true;
}

SDValue RMTargetLowering::LowerReturn(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::OutputArg> &Outs,
    const SmallVectorImpl<SDValue> &OutVals, const SDLoc &DL,
    SelectionDAG &DAG) const {
  // 多返回值（例如 {i64,i64} 结构体或 __int128 按值返回）：按 RetCC_RM 的
  // 分配顺序写进 r21, r22, ...（与参数寄存器同一序列）。
  //
  // 关键：每个返回寄存器都要作为 Register 操作数挂到 RET 节点上，最终变成
  // RET 的隐式使用——否则只写 r21 的时候 r22 的 COPY 会被死代码消除/寄存器
  // 分配当成死拷贝删掉（-O2 暴露；结构体/i128 返回值会只剩第一个字）。
  // 与 RISC-V 的 PseudoRET（LowerReturn 填 Glue + DAG.getRegister）同一机制。
  SmallVector<CCValAssign, 4> RVLocs;
  CCState CCInfo(CallConv, IsVarArg, DAG.getMachineFunction(), RVLocs,
                 *DAG.getContext());
  CCInfo.AnalyzeReturn(Outs, RetCC_RM);
  SDValue Glue;
  SmallVector<SDValue, 4> RetOps(1, Chain);
  for (auto &VA : RVLocs) {
    if (!VA.isRegLoc())
      report_fatal_error("RM: 返回值走栈暂不支持");
    Chain = DAG.getCopyToReg(Chain, DL, VA.getLocReg(), OutVals[VA.getValNo()],
                             Glue);
    Glue = Chain.getValue(1);
    RetOps.push_back(DAG.getRegister(VA.getLocReg(), VA.getLocVT()));
  }
  RetOps[0] = Chain;
  if (Glue.getNode())
    RetOps.insert(RetOps.begin() + 1, Glue);
  return DAG.getNode(RMISD::RET, DL, MVT::Other, RetOps);
}

SDValue RMTargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  MachineFunction &MF = DAG.getMachineFunction();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  MachineRegisterInfo &RegInfo = MF.getRegInfo();
  RMMachineFunctionInfo *FuncInfo = MF.getInfo<RMMachineFunctionInfo>();
  EVT PtrVT = getPointerTy(DAG.getDataLayout());

  const TargetRegisterClass *GPRRC = getRegClassFor(MVT::i64);

  SmallVector<CCValAssign, 16> ArgLocs;
  CCState CCInfo(CallConv, IsVarArg, MF, ArgLocs, *DAG.getContext());
  CCInfo.AnalyzeFormalArguments(Ins, CC_RM);

  for (auto &VA : ArgLocs) {
    if (VA.isRegLoc()) {
      // 标准做法：为物理寄存器参数建立 live-in 虚拟寄存器，既让 -O2 的
      // 机器码校验知道入口值有定义，也让寄存器分配器可以自由选择目标寄存器。
      const TargetRegisterClass *RC = getRegClassFor(VA.getLocVT());
      Register VReg = RegInfo.createVirtualRegister(RC ? RC : GPRRC);
      RegInfo.addLiveIn(VA.getLocReg(), VReg);
      InVals.push_back(DAG.getCopyFromReg(Chain, DL, VReg, VA.getLocVT()));
      continue;
    }
    assert(VA.isMemLoc() && "CC_RM 只产生寄存器或栈位置");
    // 栈参数（第 9 个及以后的参数）：调用者把它们放在 调用者 sp+0,
    // sp+8, ...，即 "进入函数时的 sp + LocMemOffset"。
    // 用固定栈对象表示：SPOffset 就是相对进入时 sp 的偏移，
    // RMRegisterInfo::eliminateFrameIndex 会再加上 StackSize 得到相对
    // 当前 sp 的偏移。
    unsigned Size = std::max<unsigned>(8, VA.getLocVT().getStoreSize());
    int FI = MFI.CreateFixedObject(Size, VA.getLocMemOffset(),
                                   /*IsImmutable=*/true);
    SDValue FIN = DAG.getFrameIndex(FI, PtrVT);
    InVals.push_back(DAG.getLoad(
        VA.getLocVT(), DL, Chain, FIN, MachinePointerInfo::getFixedStack(MF, FI)));
  }

  if (!IsVarArg)
    return Chain;

  //===--------------------------------------------------------------------===//
  // M6 variadic functions: build the va_list argument save area.
  //
  // The va_list is a single "void *cursor" that walks 8-byte argument slots
  // (see docs/RM-ABI-syscall.md).  For a printf-style function the unnamed
  // arguments arrive in r21..r28 and then on the caller stack, and the cursor
  // must step seamlessly from the last register slot into the first stack
  // argument.  That is achieved by saving the argument registers that the
  // named formals did not consume into a fixed stack object whose top ends
  // exactly at the incoming stack pointer:
  //
  //   incoming sp -+-- (highest address)
  //                |  stack argument 0      (caller outgoing area)
  //                |  stack argument 1
  //    incoming sp -+  <- cursor enters here after the last saved register
  //                |  saved r28   (only if unused by named args)
  //                |  saved r27
  //                |  ...
  //                |  saved r<Idx>          <- va_start cursor starts here
  //   cursor base  +-- (lowest address)
  //
  // Only the registers Idx..7 are saved (Idx = first argument register not
  // used by a named formal); the fixed object gets SPOffset = -SaveSize so
  // PEI keeps it at the top of this frame.
  //===--------------------------------------------------------------------===//
  unsigned Idx = CCInfo.getFirstUnallocated(ArrayRef<MCPhysReg>(RMArgRegs));
  int FI;
  if (Idx == NumRMArgRegs) {
    // All argument registers are taken by named arguments: the unnamed ones
    // are all in the caller's stack area, past the named stack arguments.
    FI = MFI.CreateFixedObject(8, (int64_t)CCInfo.getStackSize(),
                               /*IsImmutable=*/true);
  } else {
    // One fixed object per saved register slot, at
    //   incoming sp - SaveSize + 8*i  (i = 0 .. NumRMArgRegs-Idx-1)
    // so slot 0 is the va_list cursor base and the last slot ends exactly at
    // the incoming sp.  Per-slot objects keep the stores encodable as
    // "sd rX, imm(r18)" instead of a materialised sp+offset address.
    int64_t SaveSize = 8 * (int64_t)(NumRMArgRegs - Idx);
    FuncInfo->setVarArgsSaveSize(SaveSize);
    SmallVector<SDValue, 8> OutChains;
    for (unsigned I = Idx; I != NumRMArgRegs; ++I) {
      int SlotFI = MFI.CreateFixedObject(
          8, -SaveSize + 8 * (int64_t)(I - Idx), /*IsImmutable=*/false);
      if (I == Idx)
        FI = SlotFI;
      Register LiveIn = RegInfo.createVirtualRegister(&RM::GPRRegClass);
      RegInfo.addLiveIn(RMArgRegs[I], LiveIn);
      SDValue ArgValue = DAG.getCopyFromReg(Chain, DL, LiveIn, MVT::i64);
      SDValue FIN = DAG.getFrameIndex(SlotFI, PtrVT);
      OutChains.push_back(DAG.getStore(
          Chain, DL, ArgValue, FIN,
          MachinePointerInfo::getFixedStack(MF, SlotFI)));
    }
    OutChains.push_back(Chain);
    Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, OutChains);
  }
  FuncInfo->setVarArgsFrameIndex(FI);
  return Chain;
}

SDValue RMTargetLowering::LowerCall(TargetLowering::CallLoweringInfo &CLI,
                                    SmallVectorImpl<SDValue> &InVals) const {
  SelectionDAG &DAG = CLI.DAG;
  SDLoc DL = CLI.DL;
  SDValue Chain = CLI.Chain;
  MachineFunction &MF = DAG.getMachineFunction();
  EVT PtrVT = getPointerTy(DAG.getDataLayout());

  // 目前不生成尾调用（-O0 下不会出现尾调用优化）。
  CLI.IsTailCall = false;

  SmallVector<CCValAssign, 16> ArgLocs;
  CCState CCInfo(CLI.CallConv, CLI.IsVarArg, MF, ArgLocs, *DAG.getContext());
  CCInfo.AnalyzeCallOperands(CLI.Outs, CC_RM);

  // 出栈参数区：CALLSEQ_START/END 让 PEI 把 MaxCallFrameSize 计入本函数
  // 栈帧（RMFrameLowering::hasReservedCallFrame() 为真），因此调用点
  // 不再需要显式调整 sp：序言已经一次性把整帧（含出栈参数区）减掉。
  // ADJCALLSTACKDOWN/UP 伪指令随后被 RMFrameLowering 删除。
  uint64_t NumBytes = CCInfo.getStackSize();
  Chain = DAG.getCALLSEQ_START(Chain, NumBytes, /*OutSize=*/0, DL);

  SmallVector<SDValue, 8> MemOpChains;
  SmallVector<std::pair<unsigned, SDValue>, 8> RegsToPass;
  // sp 本身作为出栈参数区的基址（序言已经把整帧下移，帧底就是 sp+0）。
  SDValue StackPtr = DAG.getRegister(RM::R18, PtrVT);
  for (auto &VA : ArgLocs) {
    SDValue Val = CLI.OutVals[VA.getValNo()];
    if (VA.isRegLoc()) {
      RegsToPass.push_back({VA.getLocReg(), Val});
      continue;
    }
    assert(VA.isMemLoc() && "CC_RM 只产生寄存器或栈位置");
    // 出栈参数位于 sp+0, sp+8, ...（栈帧最低处）。
    unsigned Off = VA.getLocMemOffset();
    SDValue Addr = StackPtr;
    if (Off)
      Addr = DAG.getNode(ISD::ADD, DL, PtrVT, StackPtr,
                         DAG.getConstant(Off, DL, PtrVT));
    MemOpChains.push_back(DAG.getStore(
        Chain, DL, Val, Addr, MachinePointerInfo::getStack(MF, Off)));
  }
  if (!MemOpChains.empty())
    Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, MemOpChains);

  // 寄存器参数：r21..r28（行为与 M5 之前完全一致）。
  for (auto &Reg : RegsToPass)
    Chain = DAG.getCopyToReg(Chain, DL, Reg.first, Reg.second);

  // 目标地址：全局符号转成 target global address。
  //
  // ExternalSymbol 同样必须转成 **Target**ExternalSymbol：CLI.Callee 可能来自
  // 合法化器生成的 libcall（ExpandLibCall 用 DAG.getExternalSymbol 造出来），
  // 那是非 target 形态。漏掉这一步，DAG 里就会留下一个裸 ISD::ExternalSymbol，
  // 选择器发 CALLR 时把它当普通寄存器操作数带进去，最终报
  // "cannot select node i64 = ExternalSymbol" 而崩溃 —— musl 的 aio.c 就挂了
  // 在这里（libcall 展开后调用点拿到的正是非 target ExternalSymbol）。
  SDValue Callee = CLI.Callee;
  if (auto *G = dyn_cast<GlobalAddressSDNode>(Callee))
    Callee = DAG.getTargetGlobalAddress(G->getGlobal(), DL,
                                        getPointerTy(DAG.getDataLayout()),
                                        G->getOffset());
  else if (auto *ES = dyn_cast<ExternalSymbolSDNode>(Callee))
    Callee = DAG.getTargetExternalSymbol(
        ES->getSymbol(), getPointerTy(DAG.getDataLayout()));

  // RMISD::CALL：操作数 = {callee, [参数寄存器(隐式使用)...], chain}，
  // 结果 = {chain, glue}。
  //
  // 参数寄存器必须以"隐式使用"出现在调用指令上：调用指令把它们全部列在
  // Defs 里（调用破坏），若不声明使用，-O0 的 FastRA 会把"写参数寄存器"的
  // COPY 当成死定义删掉 —— 当一个值同时喂两个参数寄存器时（例如
  // rm_write(1, "\n", 1) 中 fd 与 len 都是常数 1）必现，参数就丢了。
  SmallVector<SDValue, 12> CallOps;
  CallOps.push_back(Callee);
  for (auto &Reg : RegsToPass)
    CallOps.push_back(DAG.getRegister(Reg.first, Reg.second.getValueType()));
  CallOps.push_back(Chain);
  SDValue Call = DAG.getNode(RMISD::CALL, DL, {MVT::Other, MVT::Glue}, CallOps);
  Chain = Call.getValue(0);
  SDValue CallGlue = Call.getValue(1);

  SDValue CallSeqEnd = DAG.getCALLSEQ_END(Chain, NumBytes, /*OutSize=*/0,
                                          CallGlue, DL);
  Chain = CallSeqEnd.getValue(0);

  // 返回值：按 CC_RM/AnalyzeReturn 分配的顺序从 r21, r22, ... 取回。
  // 单个返回值是最常见的路径；结构体按值返回会拆成多个标量部分。
  if (CLI.Ins.empty())
    return Chain;
  SmallVector<CCValAssign, 4> RVLocs;
  CCState RetCCInfo(CLI.CallConv, CLI.IsVarArg, MF, RVLocs,
                    *DAG.getContext());
  RetCCInfo.AnalyzeCallResult(CLI.Ins, RetCC_RM);
  SDValue Glue = CallSeqEnd.getValue(1);
  for (auto &VA : RVLocs) {
    if (!VA.isRegLoc())
      report_fatal_error("RM: 返回值走栈暂不支持");
    EVT RetVT = VA.getLocVT();
    // 第一个返回值消费 CALLSEQ_END 的 glue，后续按 chain 顺序读取即可。
    SDValue Ret = InVals.empty() && VA.getValNo() == RVLocs.front().getValNo()
                      ? DAG.getCopyFromReg(Chain, DL, VA.getLocReg(), RetVT, Glue)
                      : DAG.getCopyFromReg(Chain, DL, VA.getLocReg(), RetVT);
    InVals.push_back(Ret.getValue(0));
    Chain = Ret.getValue(1);
  }
  return Chain;
}

//===----------------------------------------------------------------------===//
// M6: va_start / va_arg lowering (see docs/RM-ABI-syscall.md).
//
// Layout (chosen to match clang's builtin va_list for the RISC-V flavoured IR
// we compile: "void *cursor", 8-byte slots, cursor advances by +8 per va_arg):
//
//   va_start(ap, last):  ap = &save_area[first unnamed argument slot]
//   va_arg(ap, T):       p = ap; ap = p + 8; value = *(T *)p
//
// The save area is the fixed stack object built by LowerFormalArguments: the
// unused argument registers in front, the caller's stack arguments right
// behind, so a plain pointer walk covers both.
//===----------------------------------------------------------------------===//

SDValue RMTargetLowering::LowerGlobalTLSAddress(SDValue Op,
                                                SelectionDAG &DAG) const {
  const GlobalAddressSDNode *GA = cast<GlobalAddressSDNode>(Op);
  SDLoc DL(Op);
  EVT PtrVT = getPointerTy(DAG.getDataLayout());
  TLSModel::Model Model = getTargetMachine().getTLSModel(GA->getGlobal());

  switch (Model) {
  case TLSModel::InitialExec: {
    // PIC 下的 initial-exec：GOT 槽里放符号的 TP 相对偏移（静态链接由 lld
    // 填；共享库由 ldso 的 REL_TPOFF 填），地址 = tp + *(GOT 槽)。
    if (getTargetMachine().getRelocationModel() == Reloc::PIC_) {
      SDValue TGA = DAG.getTargetGlobalAddress(GA->getGlobal(), DL, PtrVT, 0);
      SDValue Slot = DAG.getNode(RMISD::TLS_IE_ADDR, DL, PtrVT, TGA);
      SDValue Off = DAG.getLoad(PtrVT, DL, DAG.getEntryNode(), Slot,
                                MachinePointerInfo(), Align(8));
      SDValue TP = DAG.getRegister(RM::R17, PtrVT);
      SDValue Base = DAG.getNode(ISD::ADD, DL, PtrVT, TP, Off);
      if (GA->getOffset() == 0)
        return Base;
      return DAG.getNode(ISD::ADD, DL, PtrVT, Base,
                         DAG.getConstant(GA->getOffset(), DL, PtrVT));
    }
    [[fallthrough]];
  }
  case TLSModel::LocalExec: {
    // 静态 TLS：链接器给出符号相对 tp 的偏移，地址 = tp + 偏移。
    // 静态链接下 initial-exec 与 local-exec 等价（不经 GOT）。
    SDValue TGA = DAG.getTargetGlobalAddress(GA->getGlobal(), DL, PtrVT, 0);
    SDValue Base = DAG.getNode(RMISD::TLS_ADDR, DL, PtrVT, TGA);
    if (GA->getOffset() == 0)
      return Base;
    return DAG.getNode(ISD::ADD, DL, PtrVT, Base,
                       DAG.getConstant(GA->getOffset(), DL, PtrVT));
  }
  case TLSModel::GeneralDynamic:
  case TLSModel::LocalDynamic: {
    // 动态 TLS：把 {module, offset} 参数对的地址传给 __tls_get_addr。
    // lld 为 TLS 符号在 .got 里分配一对槽（R_RM_TLS_DTPMOD64 +
    // R_RM_TLS_DTPREL64），GOT_CG 物化该对的首地址；__tls_get_addr 返回
    // TLS 块内地址。与 RISC-V/AArch64 的 general-dynamic 模型一致。
    SDValue TGA = DAG.getTargetGlobalAddress(GA->getGlobal(), DL, PtrVT, 0);
    SDValue PairLo = DAG.getNode(RMISD::TLS_GD_ADDR, DL, PtrVT, TGA);

    IntegerType *ArgTy = Type::getInt64Ty(*DAG.getContext());
    ArgListTy Args;
    Args.emplace_back(PairLo, ArgTy);
    TargetLowering::CallLoweringInfo CLI(DAG);
    CLI.setDebugLoc(DL)
        .setChain(DAG.getEntryNode())
        .setLibCallee(CallingConv::C, ArgTy,
                      DAG.getExternalSymbol("__tls_get_addr", PtrVT),
                      std::move(Args));
    SDValue Call = LowerCallTo(CLI).first;
    if (GA->getOffset() == 0)
      return Call;
    return DAG.getNode(ISD::ADD, DL, PtrVT, Call,
                       DAG.getConstant(GA->getOffset(), DL, PtrVT));
  }
  }
}

SDValue RMTargetLowering::LowerVASTART(SDValue Op, SelectionDAG &DAG) const {
  MachineFunction &MF = DAG.getMachineFunction();
  RMMachineFunctionInfo *FuncInfo = MF.getInfo<RMMachineFunctionInfo>();
  SDLoc DL(Op);
  EVT PtrVT = getPointerTy(DAG.getDataLayout());

  int FI = FuncInfo->getVarArgsFrameIndex();
  if (FI == 0)  // fixed stack objects use negative frame indices
    report_fatal_error("RM: va_start used in a function without varargs save "
                       "area (function is not variadic)");

  // vastart 只把第一个可变参数的地址写入 va_list 变量。
  SDValue SrcPtr = DAG.getFrameIndex(FI, PtrVT);
  const Value *SV = cast<SrcValueSDNode>(Op.getOperand(2))->getValue();
  return DAG.getStore(Op.getOperand(0), DL, SrcPtr, Op.getOperand(1),
                      MachinePointerInfo(SV));
}

SDValue RMTargetLowering::LowerVAARG(SDValue Op, SelectionDAG &DAG) const {
  SDNode *Node = Op.getNode();
  EVT VT = Node->getValueType(0);
  SDValue Chain = Node->getOperand(0);
  SDValue VAListPtr = Node->getOperand(1);
  const Value *SV = cast<SrcValueSDNode>(Node->getOperand(2))->getValue();
  SDLoc DL(Op);
  EVT PtrVT = getPointerTy(DAG.getDataLayout());

  // 游标：cursor = *ap; *ap = cursor + 8; 值从 cursor 读。
  SDValue Cursor =
      DAG.getLoad(PtrVT, DL, Chain, VAListPtr, MachinePointerInfo(SV));
  Chain = Cursor.getValue(1);
  SDValue Next = DAG.getNode(ISD::ADD, DL, PtrVT, Cursor,
                             DAG.getConstant(8, DL, PtrVT));
  Chain = DAG.getStore(Chain, DL, Next, VAListPtr, MachinePointerInfo(SV));

  // 每个参数占 8 字节槽；f32 只读低 32 位，整数类型在类型合法化后统一为
  // i64（更窄的类型先按 8 字节读再截断）。
  EVT LoadVT = MVT::i64;
  if (VT.isFloatingPoint())
    LoadVT = VT;
  SDValue Val = DAG.getLoad(LoadVT, DL, Chain, Cursor, MachinePointerInfo());
  Chain = Val.getValue(1);
  if (LoadVT != VT)
    Val = DAG.getNode(ISD::TRUNCATE, DL, VT, Val);
  return DAG.getMergeValues({Val, Chain}, DL);
}

unsigned RMTargetLowering::getJumpTableEncoding() const {
  return MachineJumpTableInfo::EK_LabelDifference32;
}

bool RMTargetLowering::isFPImmLegal(const APFloat &Imm, EVT VT,
                                   bool ForCodeSize) const {
  return VT == MVT::f32 || VT == MVT::f64 || VT == MVT::f16 ||
         VT == MVT::bf16;
}
