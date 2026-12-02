add_llvm_component_group(RM)

set(LLVM_TARGET_DEFINITIONS RM.td)

tablegen(LLVM RMGenAsmMatcher.inc -gen-asm-matcher)
tablegen(LLVM RMGenAsmWriter.inc -gen-asm-writer)
tablegen(LLVM RMGenCallingConv.inc -gen-callingconv)
tablegen(LLVM RMGenDAGISel.inc -gen-dag-isel)
tablegen(LLVM RMGenDisassemblerTables.inc -gen-disassembler)
tablegen(LLVM RMGenInstrInfo.inc -gen-instr-info)
tablegen(LLVM RMGenMCCodeEmitter.inc -gen-emitter)
tablegen(LLVM RMGenRegisterInfo.inc -gen-register-info)
tablegen(LLVM RMGenSDNodeInfo.inc -gen-sd-node-info)
tablegen(LLVM RMGenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(RMCommonTableGen)

add_llvm_target(RMCodeGen
  RMAsmPrinter.cpp
  RMDelaySlotFiller.cpp
  RMFrameLowering.cpp
  RMInstrInfo.cpp
  RMISelDAGToDAG.cpp
  RMISelLowering.cpp
  RMMachineFunctionInfo.cpp
  RMMCInstLower.cpp
  RMMemAluCombiner.cpp
  RMRegisterInfo.cpp
  RMSelectionDAGInfo.cpp
  RMSubtarget.cpp
  RMTargetMachine.cpp
  RMTargetObjectFile.cpp

  LINK_COMPONENTS
  Analysis
  AsmPrinter
  CodeGen
  CodeGenTypes
  Core
  RMAsmParser
  RMDesc
  RMInfo
  MC
  SelectionDAG
  Support
  Target
  TargetParser
  TransformUtils

  ADD_TO_COMPONENT
  RM
  )

add_subdirectory(AsmParser)
add_subdirectory(Disassembler)
add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
