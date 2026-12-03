include_directories( ${CMAKE_CURRENT_BINARY_DIR}/.. ${CMAKE_CURRENT_SOURCE_DIR}/.. )

add_llvm_component_library(LLVMRMCodeGen
  RMAsmPrinter.cpp
  RMFrameLowering.cpp
  RMInstrInfo.cpp
  RMMachineFunctionInfo.cpp
  RMISelDAGToDAG.cpp
  RMISelLowering.cpp
  RMMCInstLower.cpp
  RMRegisterInfo.cpp
  RMSubtarget.cpp
  RMTargetMachine.cpp
  RMTargetObjectFile.cpp

  LINK_COMPONENTS
  AsmPrinter
  CodeGen
  Core
  MC
  RMDesc
  RMInfo
  SelectionDAG
  Support
  Target
  TargetParser

  ADD_TO_COMPONENT
  RM
  )

add_dependencies(LLVMRMCodeGen RMCommonTableGen)
