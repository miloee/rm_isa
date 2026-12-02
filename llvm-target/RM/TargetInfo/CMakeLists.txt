add_llvm_component_library(LLVMRMInfo
  RMTargetInfo.cpp

  LINK_COMPONENTS
  MC
  Support

  ADD_TO_COMPONENT
  RM
  )
