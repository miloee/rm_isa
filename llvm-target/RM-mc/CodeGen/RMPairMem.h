//===- RMPairMem.h - pair adjacent 64-bit loads/stores -*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_RM_RMPAIRMEM_H
#define LLVM_LIB_TARGET_RM_RMPAIRMEM_H

#include "llvm/Pass.h"

namespace llvm {
FunctionPass *createRMPairMemPass();
} // namespace llvm

#endif
