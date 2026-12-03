include_directories( ${CMAKE_CURRENT_BINARY_DIR}/.. ${CMAKE_CURRENT_SOURCE_DIR}/.. )

add_llvm_component_library(LLVMRMDesc
  RMAsmBackend.cpp
  RMELFObjectWriter.cpp
  RMInstPrinter.cpp
  RMMCAsmInfo.cpp
  RMMCCodeEmitter.cpp
  RMMCTargetDesc.cpp

  LINK_COMPONENTS
  MC
  MCDisassembler
  RMInfo
  Support
  TargetParser

  ADD_TO_COMPONENT
  RM
  )

add_dependencies(LLVMRMDesc RMCommonTableGen)
