add_llvm_component_library(LLVMRMDisassembler
  RMDisassembler.cpp

  LINK_COMPONENTS
  CodeGenTypes
  RMDesc
  RMInfo
  MC
  MCDisassembler
  Support

  ADD_TO_COMPONENT
  RM
  )
