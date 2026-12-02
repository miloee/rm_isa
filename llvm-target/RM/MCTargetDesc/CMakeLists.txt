add_llvm_component_library(LLVMRMDesc
  RMAsmBackend.cpp
  RMELFObjectWriter.cpp
  RMInstPrinter.cpp
  RMMCAsmInfo.cpp
  RMMCCodeEmitter.cpp
  RMMCTargetDesc.cpp

  LINK_COMPONENTS
  RMInfo
  MC
  MCDisassembler
  Support
  TargetParser

  ADD_TO_COMPONENT
  RM
)
