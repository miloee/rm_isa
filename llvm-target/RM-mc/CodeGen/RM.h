//===- RM.h - Top-level RM backend interface --------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RM_H
#define LLVM_LIB_TARGET_RM_RM_H

#include "llvm/Pass.h"
#include "llvm/Support/CodeGen.h"
#include <memory>

namespace llvm {
class FunctionPass;
class MachineFunctionPass;
class RMTargetMachine;
class PassRegistry;

FunctionPass *createRMISelDag(RMTargetMachine &TM, CodeGenOptLevel OptLevel);
void initializeRMAsmPrinterPass(PassRegistry &);
void initializeRMDAGToDAGISelLegacyPass(PassRegistry &);
} // namespace llvm

#endif
