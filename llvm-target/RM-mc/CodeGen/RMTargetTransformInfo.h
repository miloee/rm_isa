//===- RMTargetTransformInfo.h - RM TTI --------------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMTARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_RM_RMTARGETTRANSFORMINFO_H

#include "RMSubtarget.h"
#include "RMTargetMachine.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/BasicTTIImpl.h"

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

  unsigned getRegisterBitWidth(TargetTransformInfo::RegisterKind K) const {
    return 64;
  }
};

} // namespace llvm

#endif
