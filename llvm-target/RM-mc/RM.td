//===- RM.td - Describe the RM Target Machine --------------*- tablegen -*-===//

include "llvm/Target/Target.td"
include "RMSchedule.td"
include "RMRegisterInfo.td"
include "RMCallingConv.td"
include "RMISel.td"
include "RMInstrInfo.td"
include "RMRelocInstrInfo.td"

defm : RemapAllTargetPseudoPointerOperands<GPR>;

def RMInstrInfo : InstrInfo;

def : ProcessorModel<"generic", RMSchedModel, []>;

def RMInstPrinter : AsmWriter {
  string AsmWriterClassName = "InstPrinter";
  bit isMCAsmWriter = 1;
}

def RM : Target {
  let InstructionSet = RMInstrInfo;
  let AssemblyWriters = [RMInstPrinter];
}
