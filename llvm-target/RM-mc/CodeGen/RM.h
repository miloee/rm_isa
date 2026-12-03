//===- RM.h - Top-level RM backend interface --------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RM_H
#define LLVM_LIB_TARGET_RM_RM_H

#include "llvm/Pass.h"
#include <memory>

namespace llvm {
class FunctionPass;
class MachineFunctionPass;
class RMTargetMachine;
class PassRegistry;

MachineFunctionPass *createRMISelDag(RMTargetMachine &TM);
void initializeRMAsmPrinterPass(PassRegistry &);
void initializeRMDAGToDAGISelLegacyPass(PassRegistry &);
} // namespace llvm

#endif
