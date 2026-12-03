//===- RMISelLowering.h - RM DAG Lowering -----------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMISELLOWERING_H
#define LLVM_LIB_TARGET_RM_RMISELLOWERING_H

#include "RMRegisterInfo.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/CodeGen/TargetLowering.h"

#define GET_SDNODE_ENUM
#include "RMGenSDNodeInfo.inc"

namespace llvm {
class RMSubtarget;

class RMTargetLowering : public TargetLowering {
public:
  RMTargetLowering(const TargetMachine &TM, const RMSubtarget &STI);

  SDValue LowerOperation(SDValue Op, SelectionDAG &DAG) const override;
  SDValue LowerReturn(SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
                      const SmallVectorImpl<ISD::OutputArg> &Outs,
                      const SmallVectorImpl<SDValue> &OutVals, const SDLoc &DL,
                      SelectionDAG &DAG) const override;
  SDValue LowerFormalArguments(SDValue Chain, CallingConv::ID CallConv,
                               bool IsVarArg,
                               const SmallVectorImpl<ISD::InputArg> &Ins,
                               const SDLoc &DL, SelectionDAG &DAG,
                               SmallVectorImpl<SDValue> &InVals) const override;
  SDValue LowerCall(TargetLowering::CallLoweringInfo &CLI,
                    SmallVectorImpl<SDValue> &InVals) const override;
  // 跳转表用 "相对表基址的 32 位标签差"：表与基本块同段，避免跨段临时符号
  // 重定位问题（绝对地址表需要 .rodata 里引用 .text 的 .LBB 临时符号）。
  unsigned getJumpTableEncoding() const override;

  bool isFPImmLegal(const APFloat &Imm, EVT VT,
                    bool ForCodeSize) const override;

private:
  SDValue LowerVASTART(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerVAARG(SDValue Op, SelectionDAG &DAG) const;
};

} // namespace llvm

#endif
