//===-- RM.h - Top-level interface for RM representation --*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the entry points for global functions defined in the LLVM
// RM back-end.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_RM_RM_H
#define LLVM_LIB_TARGET_RM_RM_H

#include "llvm/Pass.h"

namespace llvm {
class FunctionPass;
class RMTargetMachine;
class PassRegistry;

// createRMISelDag - This pass converts a legalized DAG into a
// RM-specific DAG, ready for instruction scheduling.
FunctionPass *createRMISelDag(RMTargetMachine &TM);

// createRMDelaySlotFillerPass - This pass fills delay slots
// with useful instructions or nop's
FunctionPass *createRMDelaySlotFillerPass(const RMTargetMachine &TM);

// createRMMemAluCombinerPass - This pass combines loads/stores and
// arithmetic operations.
FunctionPass *createRMMemAluCombinerPass();

// createRMSetflagAluCombinerPass - This pass combines SET_FLAG and ALU
// operations.
FunctionPass *createRMSetflagAluCombinerPass();

void initializeRMAsmPrinterPass(PassRegistry &);
void initializeRMDAGToDAGISelLegacyPass(PassRegistry &);
void initializeRMMemAluCombinerPass(PassRegistry &);

} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_RM_H
