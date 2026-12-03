//===- RMTargetObjectFile.h - RM Object File Info ----------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMTARGETOBJECTFILE_H
#define LLVM_LIB_TARGET_RM_RMTARGETOBJECTFILE_H

#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"

namespace llvm {
class RMTargetObjectFile : public TargetLoweringObjectFileELF {
public:
  void Initialize(MCContext &Ctx, const TargetMachine &TM) override;
};
} // namespace llvm

#endif
