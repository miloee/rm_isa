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

  // C11 atomics（ABI 评审后，2026-12-15）：
  //   * 32/64 位 atomicrmw 的常见操作 -> 直接用 ISA 的 amo*.w/.d
  //     （RMISelDAGToDAG.cpp 里选择）；
  //   * 32/64 位 cmpxchg -> 直接用 ISA 的 cas.w/cas.d：AtomicExpand 保留
  //     cmpxchg，SelectionDAG 默认把 ATOMIC_CMP_SWAP_WITH_SUCCESS 展开成
  //     ATOMIC_CMP_SWAP + 比较，选择器再把 ATOMIC_CMP_SWAP 选成 cas；
  //   * 原子 load/store 仍是普通 ld/sd（RM 的对齐 32/64 位访存是
  //     single-copy atomic 的）；8/16 位 RMW/cmpxchg 及不支持的 RMW 操作
  //     仍按 NotAtomic 展开（单核正确，多核不安全）；
  //   * 排序：amo/cas 指令没有 aq/rl 位，顺序语义由 ISA 的 fence 提供；
  //     seq_cst/acq_rel 的 RMW/CAS 目前不会自动插 fence（见
  //     docs/RM-ABI-对比评审.md §10）。
  AtomicExpansionKind shouldExpandAtomicLoadInIR(LoadInst *) const override {
    return AtomicExpansionKind::NotAtomic;
  }
  AtomicExpansionKind shouldExpandAtomicStoreInIR(StoreInst *) const override {
    return AtomicExpansionKind::NotAtomic;
  }
  AtomicExpansionKind
  shouldExpandAtomicCmpXchgInIR(const AtomicCmpXchgInst *CI) const override {
    unsigned Size = CI->getCompareOperand()->getType()->getPrimitiveSizeInBits();
    if (Size == 32 || Size == 64)
      return AtomicExpansionKind::None;
    return AtomicExpansionKind::NotAtomic;
  }
  AtomicExpansionKind
  shouldExpandAtomicRMWInIR(const AtomicRMWInst *RMW) const override {
    // i32/i64 的常见 RMW 直接用 ISA 的 AMO 指令（选择器里实现）；
    // 其余宽度/操作走 NotAtomic 展开（单核正确）。
    if (RMW->getType()->isIntegerTy(32) || RMW->getType()->isIntegerTy(64)) {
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
