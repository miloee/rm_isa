//===- RMRedundantExtensionElim.h - RM redundant extension elimination -*-===//
#ifndef LLVM_LIB_TARGET_RM_CODEGEN_RMREDUNDANTEXTENSIONELIM_H
#define LLVM_LIB_TARGET_RM_CODEGEN_RMREDUNDANTEXTENSIONELIM_H

#include "llvm/Pass.h"

namespace llvm {
FunctionPass *createRMRedundantExtensionElimPass();
} // namespace llvm

#endif
