//===- RMTargetInfo.cpp - RM Target Info ------------------*- C++ -*-===//

#include "RMTargetInfo.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

Target &llvm::getTheRMTarget() {
  static Target TheRMTarget;
  return TheRMTarget;
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeRMTargetInfo() {
  RegisterTarget<Triple::rm> X(getTheRMTarget(), "rm", "RM (RISC-V MILO)", "RM");
}
