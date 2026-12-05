//===- RMPreCoalesceSink.h - sink single-use ALU defs toward their copy -*-===//
#ifndef LLVM_LIB_TARGET_RM_CODEGEN_RMPRECOALESCESINK_H
#define LLVM_LIB_TARGET_RM_CODEGEN_RMPRECOALESCESINK_H

#include "llvm/Pass.h"

namespace llvm {
FunctionPass *createRMPreCoalesceSinkPass();
} // namespace llvm

#endif
