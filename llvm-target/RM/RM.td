//===- RM.td - Describe the RM Target Machine --------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// Target-independent interfaces which we are implementing
//===----------------------------------------------------------------------===//

include "llvm/Target/Target.td"

//===----------------------------------------------------------------------===//
// Register File, Calling Conv, Instruction Descriptions
//===----------------------------------------------------------------------===//

include "RMSchedule.td"
include "RMRegisterInfo.td"
include "RMCallingConv.td"
include "RMInstrInfo.td"

defm : RemapAllTargetPseudoPointerOperands<GPR>;

def RMInstrInfo : InstrInfo;

//===----------------------------------------------------------------------===//
// RM processors supported.
//===----------------------------------------------------------------------===//

def : ProcessorModel<"generic", RMSchedModel, []>;
def : ProcessorModel<"v11", RMSchedModel, []>;

def RMInstPrinter : AsmWriter {
  string AsmWriterClassName  = "InstPrinter";
  bit isMCAsmWriter = 1;
}

//===----------------------------------------------------------------------===//
// Declare the target which we are implementing
//===----------------------------------------------------------------------===//

def RM : Target {
  // Pull in Instruction Info:
  let InstructionSet = RMInstrInfo;
  let AssemblyWriters = [RMInstPrinter];
}
