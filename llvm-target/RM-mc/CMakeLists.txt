add_llvm_component_group(RM)

set(LLVM_TARGET_DEFINITIONS RM.td)

tablegen(LLVM RMGenAsmMatcher.inc -gen-asm-matcher)
tablegen(LLVM RMGenAsmWriter.inc -gen-asm-writer)
tablegen(LLVM RMGenInstrInfo.inc -gen-instr-info)
tablegen(LLVM RMGenMCCodeEmitter.inc -gen-emitter)
tablegen(LLVM RMGenRegisterInfo.inc -gen-register-info)
tablegen(LLVM RMGenDisassemblerTables.inc -gen-disassembler)
tablegen(LLVM RMGenCallingConv.inc -gen-callingconv)
tablegen(LLVM RMGenSDNodeInfo.inc -gen-sd-node-info)
tablegen(LLVM RMGenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(RMCommonTableGen)

add_llvm_component_library(LLVMRM
  RMCommon.cpp
  PARTIAL_SOURCES_INTENDED

  LINK_COMPONENTS
  Support

  ADD_TO_COMPONENT
  RM
  )

add_subdirectory(AsmParser)
add_subdirectory(CodeGen)
add_subdirectory(Disassembler)
add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
