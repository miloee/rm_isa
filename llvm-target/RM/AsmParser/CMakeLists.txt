include_directories( ${CMAKE_CURRENT_BINARY_DIR}/.. ${CMAKE_CURRENT_SOURCE_DIR}/.. )

add_llvm_component_library(LLVMRMAsmParser
  RMAsmParser.cpp

  LINK_COMPONENTS
  CodeGenTypes
  RMDesc
  RMInfo
  MC
  MCParser
  Support

  ADD_TO_COMPONENT
  RM
  )

add_dependencies( LLVMRMAsmParser RMCommonTableGen )
