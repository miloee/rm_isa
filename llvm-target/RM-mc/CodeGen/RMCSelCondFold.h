//===- RMCSelCondFold.h - fold the csel condition copy into its producer -*===//
#ifndef LLVM_LIB_TARGET_RM_CODEGEN_RMCSELCONDFOLD_H
#define LLVM_LIB_TARGET_RM_CODEGEN_RMCSELCONDFOLD_H

#include "llvm/Pass.h"

namespace llvm {
FunctionPass *createRMCSelCondFoldPass();
} // namespace llvm

#endif
