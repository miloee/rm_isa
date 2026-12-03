//===- RMTargetMachine.h - RM Target Machine ---------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMTARGETMACHINE_H
#define LLVM_LIB_TARGET_RM_RMTARGETMACHINE_H

#include "RMSubtarget.h"
#include "llvm/CodeGen/CodeGenTargetMachineImpl.h"
#include <optional>

namespace llvm {

class RMTargetMachine : public CodeGenTargetMachineImpl {
  RMSubtarget Subtarget;
  std::unique_ptr<TargetLoweringObjectFile> TLOF;

public:
  RMTargetMachine(const Target &T, const Triple &TT, StringRef CPU,
                  StringRef FS, const TargetOptions &Options,
                  std::optional<Reloc::Model> RM,
                  std::optional<CodeModel::Model> CM,
                  CodeGenOptLevel OL, bool JIT);

  const RMSubtarget *getSubtargetImpl(const Function &) const override {
    return &Subtarget;
  }
  TargetTransformInfo getTargetTransformInfo(const Function &F) const override;
  MachineFunctionInfo *createMachineFunctionInfo(BumpPtrAllocator &Allocator,
                                                 const Function &F,
                                                 const TargetSubtargetInfo *STI) const override;
  TargetPassConfig *createPassConfig(PassManagerBase &PM) override;
  TargetLoweringObjectFile *getObjFileLowering() const override {
    return TLOF.get();
  }
};

} // namespace llvm

#endif
