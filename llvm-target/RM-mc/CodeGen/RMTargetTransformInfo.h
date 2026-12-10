//===- RMTargetTransformInfo.h - RM TTI --------------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMTARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_RM_RMTARGETTRANSFORMINFO_H

#include "RMSubtarget.h"
#include "RMTargetMachine.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/BasicTTIImpl.h"

#include <tuple>

namespace llvm {

class RMTTIImpl final : public BasicTTIImplBase<RMTTIImpl> {
  using BaseT = BasicTTIImplBase<RMTTIImpl>;
  friend BaseT;

  const RMSubtarget *ST;
  const RMTargetLowering *TLI;

  const RMSubtarget *getST() const { return ST; }
  const RMTargetLowering *getTLI() const { return TLI; }

public:
  explicit RMTTIImpl(const RMTargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()),
        ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()) {}

  // LSR 用 LLVM 默认代价序。
  //
  // 曾经为了"RM 没有寄存器变址寻址"而自定义过一个把 NumBaseAdds 折算成额外
  // 寄存器的代价序，逼 LSR 少合并归纳变量。但 RM 的 ISA 其实**有**索引访存
  // （lbx/lhx/lwx/ldx、sbx/shx/swx/sdx，地址 = rs1 + rs2），
  // 所以 base+index 形式不需要额外 add——选择器现在直接选成 *_X 形式
  // （见 RMISelDAGToDAG 的 LOAD/STORE case）。默认代价序反而静态更省：
  // 全套 4347 → 4257 条，LINPACK 1263 → 1191 条。
};

} // namespace llvm

#endif
