//===- RMISelLowering.cpp - RM DAG Lowering ---------------*- C++ -*-===//
#include "RMISelLowering.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/CallingConvLower.h"

using namespace llvm;

// LLVM 23.1.7 gates -gen-callingconv behind GET_CALLING_CONV_IMPL; older
// snapshots ignore the extra macro, so define both for source compatibility.
#define GET_CALLING_CONV
#define GET_CALLING_CONV_IMPL
#include "RMGenCallingConv.inc"

#define GET_SDNODE_INFO
#include "RMGenSDNodeInfo.inc"

RMTargetLowering::RMTargetLowering(const TargetMachine &TM,
                                   const RMSubtarget &STI)
    : TargetLowering(TM, STI) {
  addRegisterClass(MVT::i64, &RM::GPRRegClass);
  addRegisterClass(MVT::f64, &RM::GPRRegClass);
  addRegisterClass(MVT::f32, &RM::GPRRegClass);
  addRegisterClass(MVT::f16, &RM::GPRRegClass);
  addRegisterClass(MVT::bf16, &RM::GPRRegClass);

  // 基础 ALU 合法
  for (unsigned Op : {ISD::ADD, ISD::SUB, ISD::AND, ISD::OR, ISD::XOR,
                      ISD::MUL, ISD::SHL, ISD::SRA, ISD::SRL})
    setOperationAction(Op, MVT::i64, Legal);

  // M3: FP ops legal on the unified GPR register class (f64/f32 legal types).
  for (MVT VT : {MVT::f64, MVT::f32, MVT::f16, MVT::bf16}) {
    for (unsigned Op : {ISD::FADD, ISD::FSUB, ISD::FMUL, ISD::FDIV, ISD::FSQRT,
                        ISD::FMINNUM, ISD::FMAXNUM, ISD::FABS, ISD::FNEG,
                        ISD::FCOPYSIGN, ISD::SETCC})
      setOperationAction(Op, VT, Legal);
  }
  for (MVT VT : {MVT::f64, MVT::f32, MVT::f16, MVT::bf16}) {
    setOperationAction(ISD::FMA, VT, Expand);
    setOperationAction(ISD::FMULADD, VT, Expand);
  }
  for (MVT VT : {MVT::f32, MVT::f64})
    setOperationAction(ISD::FP_EXTEND, VT, Legal);
  for (MVT VT : {MVT::f32, MVT::f64})
    setOperationAction(ISD::FP_ROUND, VT, Legal);
  setBooleanContents(ZeroOrOneBooleanContent);
  setBooleanVectorContents(ZeroOrOneBooleanContent);

  setOperationAction(ISD::BR_CC, MVT::i64, Custom);
  // C 的 && / || / 布尔值分支会生成 BRCOND（条件为 i1 值）；
  // 统一改写成 "cond != 0" 的 BR_CC。
  setOperationAction(ISD::BRCOND, MVT::Other, Custom);
  // M4: symbol addresses are materialised by a fixed auipc + 3 x addi
  // sequence (RMISD::ADDR -> LA_CG).
  setOperationAction(ISD::GlobalAddress, MVT::i64, Custom);
  computeRegisterProperties(STI.getRegisterInfo());
}

SDValue RMTargetLowering::LowerOperation(SDValue Op, SelectionDAG &DAG) const {
  SDLoc DL(Op);
  switch (Op.getOpcode()) {
  case ISD::BRCOND: {
    SDValue Chain = Op.getOperand(0);
    SDValue Cond = Op.getOperand(1);
    SDValue BB = Op.getOperand(2);
    if (Cond.getValueType() != MVT::i64)
      Cond = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, Cond);
    SDValue Zero = DAG.getConstant(0, DL, MVT::i64);
    return DAG.getNode(RMISD::BR_CC, DL, MVT::Other, Chain, Cond, Zero,
                       DAG.getTargetConstant(ISD::SETNE, DL, MVT::i64), BB);
  }
  case ISD::BR_CC: {
    ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(1))->get();
    return DAG.getNode(RMISD::BR_CC, DL, MVT::Other, Op.getOperand(0),
                       Op.getOperand(2), Op.getOperand(3),
                       DAG.getTargetConstant(CC, DL, MVT::i64),
                       Op.getOperand(4));
  }
  case ISD::GlobalAddress: {
    const GlobalAddressSDNode *GA = cast<GlobalAddressSDNode>(Op);
    EVT PtrVT = getPointerTy(DAG.getDataLayout());
    SDValue TGA = DAG.getTargetGlobalAddress(GA->getGlobal(), DL, PtrVT,
                                             GA->getOffset());
    return DAG.getNode(RMISD::ADDR, DL, PtrVT, TGA);
  }
  default:
    return SDValue();
  }
}

SDValue RMTargetLowering::LowerReturn(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::OutputArg> &Outs,
    const SmallVectorImpl<SDValue> &OutVals, const SDLoc &DL,
    SelectionDAG &DAG) const {
  if (Outs.size() > 1)
    return SDValue();
  if (!Outs.empty())
    Chain = DAG.getCopyToReg(Chain, DL, RM::R21, OutVals[0]);
  return DAG.getNode(RMISD::RET, DL, MVT::Other, Chain);
}

SDValue RMTargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  MachineFunction &MF = DAG.getMachineFunction();
  SmallVector<CCValAssign, 16> ArgLocs;
  CCState CCInfo(CallConv, IsVarArg, MF, ArgLocs, *DAG.getContext());
  CCInfo.AnalyzeFormalArguments(Ins, CC_RM);
  for (auto &VA : ArgLocs) {
    if (VA.isRegLoc()) {
      InVals.push_back(DAG.getCopyFromReg(Chain, DL, VA.getLocReg(),
                                          VA.getLocVT()));
    } else {
      // 栈参数：暂不支持
      return SDValue();
    }
  }
  return Chain;
}

SDValue RMTargetLowering::LowerCall(TargetLowering::CallLoweringInfo &CLI,
                                    SmallVectorImpl<SDValue> &InVals) const {
  SelectionDAG &DAG = CLI.DAG;
  SDLoc DL = CLI.DL;
  SDValue Chain = CLI.Chain;
  MachineFunction &MF = DAG.getMachineFunction();

  // 参数：只支持寄存器传参（r21..r28）
  SmallVector<CCValAssign, 16> ArgLocs;
  CCState CCInfo(CLI.CallConv, CLI.IsVarArg, MF, ArgLocs, *DAG.getContext());
  CCInfo.AnalyzeCallOperands(CLI.Outs, CC_RM);
  SDValue Glue;
  for (auto &VA : ArgLocs) {
    if (!VA.isRegLoc())
      return SDValue();
    Chain = DAG.getCopyToReg(Chain, DL, VA.getLocReg(),
                             CLI.OutVals[VA.getValNo()], Glue);
  }

  // 目标地址：全局符号转成 target global address
  SDValue Callee = CLI.Callee;
  if (auto *G = dyn_cast<GlobalAddressSDNode>(Callee))
    Callee = DAG.getTargetGlobalAddress(G->getGlobal(), DL,
                                        getPointerTy(DAG.getDataLayout()),
                                        G->getOffset());

  // RMISD::CALL：结果 = {chain, glue}
  SDValue Ops[3] = {Callee, Chain, Glue};
  unsigned NumOps = Glue.getNode() ? 3 : 2;
  SDValue Call = DAG.getNode(RMISD::CALL, DL,
                             {MVT::Other, MVT::Glue},
                             ArrayRef<SDValue>(Ops, NumOps));
  Chain = Call.getValue(0);
  SDValue CallGlue = Call.getValue(1);

  // 返回值：统一寄存器模型下返回值固定放 r21
  EVT RetVT = MVT::i64;  // 当前只支持单 i64 返回值
  SDValue Ret = DAG.getCopyFromReg(Chain, DL, RM::R21, RetVT, CallGlue);
  InVals.push_back(Ret);
  return Ret.getValue(1);
}

bool RMTargetLowering::isFPImmLegal(const APFloat &Imm, EVT VT,
                                   bool ForCodeSize) const {
  return VT == MVT::f32 || VT == MVT::f64 || VT == MVT::f16 ||
         VT == MVT::bf16;
}
