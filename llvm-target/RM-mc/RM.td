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
  // 允许寄存器重命名/合并：不开的话 TableGen 会给每条指令打上
  // ExtraSrcRegAllocReq/ExtraDefRegAllocReq，寄存器分配器无法消除
  // COPY（表现为大量多余的 mv），这是 RM 相对 RISC-V 多出静态指令的
  // 一个系统性原因（RISC-V 也打开了这一项）。
  let AllowRegisterRenaming = true;
}
