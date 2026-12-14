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

// 值 V 已知零扩展到 Bits 位（V < 2^Bits）时为真。定义在 RMISelLowering.cpp，
// 选择器（RMISelDAGToDAG）复用同一份推理：zext/零扩展掩码可以据此删掉。
bool rmIsKnownZeroExtended(SDValue V, unsigned Bits, unsigned Depth = 0);

class RMTargetLowering : public TargetLowering {
public:
  RMTargetLowering(const TargetMachine &TM, const RMSubtarget &STI);

  SDValue LowerOperation(SDValue Op, SelectionDAG &DAG) const override;
  SDValue PerformDAGCombine(SDNode *N, DAGCombinerInfo &DCI) const override;

  // 单核模拟器：把所有 C11 atomics 在 IR 级展开成非原子操作
  // （AtomicExpand 的 NotAtomic 路径：普通 load/store、load-op-store、
  // cmpxchg -> load/cmp/store）。多核场景应改为 AMO/fence 或 libatomic 调用，
  // 见 docs/RM-M6-musl移植评估.md。
  AtomicExpansionKind shouldExpandAtomicLoadInIR(LoadInst *) const override {
    return AtomicExpansionKind::NotAtomic;
  }
  AtomicExpansionKind shouldExpandAtomicStoreInIR(StoreInst *) const override {
    return AtomicExpansionKind::NotAtomic;
  }
  AtomicExpansionKind
  shouldExpandAtomicCmpXchgInIR(const AtomicCmpXchgInst *) const override {
    return AtomicExpansionKind::NotAtomic;
  }
  AtomicExpansionKind
  shouldExpandAtomicRMWInIR(const AtomicRMWInst *RMW) const override {
    // i64 的常见 RMW 直接用 ISA 的 AMO 指令（选择器里实现）；
    // i32（以及其他操作/宽度）走 NotAtomic 展开（单核正确）。
    if (RMW->getType()->isIntegerTy(64)) {
      switch (RMW->getOperation()) {
      case AtomicRMWInst::Add:
      case AtomicRMWInst::And:
      case AtomicRMWInst::Or:
      case AtomicRMWInst::Xor:
      case AtomicRMWInst::Max:
      case AtomicRMWInst::Min:
      case AtomicRMWInst::UMax:
      case AtomicRMWInst::UMin:
      case AtomicRMWInst::Xchg:
        return AtomicExpansionKind::None;
      default:
        break;
      }
    }
    return AtomicExpansionKind::NotAtomic;
  }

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

  // RM 访存只有 "基址 + 按访问宽度缩放的 12 位立即数"；基址+变址要先算一条
  // add，所以不能像默认 TTI 那样把 Scale==1 的 r+r 当成合法（免费）寻址，
  // 否则 LSR 会把指针增量改写成 base+index，循环体里白白多一条 add。
  // 内联汇编约束 -> 寄存器类。"r" 必须显式映射到 GPR 类，否则后端拿不到
  // 可用寄存器，clang 直接报
  //   "could not allocate output register for constraint 'r'"
  // （musl 的 __libc_start_main 用 __asm__("" : "+r"(stage2)) 做编译器屏障）。
  std::pair<unsigned, const TargetRegisterClass *>
  getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                               StringRef Constraint, MVT VT) const override;

  bool isLegalAddressingMode(const DataLayout &DL, const AddrMode &AM,
                             Type *Ty, unsigned AS,
                             Instruction *I = nullptr) const override;

  bool isFPImmLegal(const APFloat &Imm, EVT VT,
                    bool ForCodeSize) const override;

private:
  SDValue LowerGlobalTLSAddress(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerVASTART(SDValue Op, SelectionDAG &DAG) const;
  SDValue LowerVAARG(SDValue Op, SelectionDAG &DAG) const;
};

} // namespace llvm

#endif
