//===- RMISelLowering.cpp - RM DAG Lowering ---------------*- C++ -*-===//
#include "RMISelLowering.h"
#include "RMSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/CallingConvLower.h"

using namespace llvm;

#define GET_CALLING_CONV
#include "RMGenCallingConv.inc"

#define GET_SDNODE_INFO
#include "RMGenSDNodeInfo.inc"

RMTargetLowering::RMTargetLowering(const TargetMachine &TM,
                                   const RMSubtarget &STI)
    : TargetLowering(TM, STI) {
  addRegisterClass(MVT::i64, &RM::GPRRegClass);

  // 基础 ALU 合法
  for (unsigned Op : {ISD::ADD, ISD::SUB, ISD::AND, ISD::OR, ISD::XOR,
                      ISD::MUL, ISD::SHL, ISD::SRA, ISD::SRL})
    setOperationAction(Op, MVT::i64, Legal);

  setBooleanContents(ZeroOrOneBooleanContent);
  setBooleanVectorContents(ZeroOrOneBooleanContent);

  setOperationAction(ISD::BR_CC, MVT::i64, Custom);
  computeRegisterProperties(STI.getRegisterInfo());
}

SDValue RMTargetLowering::LowerOperation(SDValue Op, SelectionDAG &DAG) const {
  SDLoc DL(Op);
  switch (Op.getOpcode()) {
  case ISD::BR_CC: {
    ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(1))->get();
    return DAG.getNode(RMISD::BR_CC, DL, MVT::Other, Op.getOperand(0),
                       Op.getOperand(2), Op.getOperand(3),
                       DAG.getTargetConstant(CC, DL, MVT::i64),
                       Op.getOperand(4));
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
  SDValue Glue;
  if (!Outs.empty())
    Chain = DAG.getCopyToReg(Chain, DL, RM::R21, OutVals[0], Glue);
  if (Glue.getNode())
    return DAG.getNode(RMISD::RET, DL, MVT::Other, Chain, Glue);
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
  return SDValue();
}
