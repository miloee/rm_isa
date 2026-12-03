//===- RMMachineFunctionInfo.h - RM Machine Function Info ---*- C++ -*-===//

#ifndef LLVM_LIB_TARGET_RM_RMMACHINEFUNCTIONINFO_H
#define LLVM_LIB_TARGET_RM_RMMACHINEFUNCTIONINFO_H

#include "llvm/CodeGen/MachineFunction.h"

namespace llvm {

class RMMachineFunctionInfo : public MachineFunctionInfo {
  int RARegSaveIndex = -1;

  // M6 varargs: frame index of the fixed stack object that the va_list cursor
  // points at.  For a variadic function it is the 8-byte-aligned save area that
  // holds the not-yet-consumed argument registers r21..r28 and is placed
  // immediately below the incoming stack pointer, so that walking it with
  // "pointer += 8" continues seamlessly into the caller's stack arguments.
  // Fixed stack objects use negative frame indices, so 0 means "no varargs".
  int VarArgsFrameIndex = 0;
  int64_t VarArgsSaveSize = 0;

public:
  int getRARegSaveIndex() const { return RARegSaveIndex; }
  void setRARegSaveIndex(int I) { RARegSaveIndex = I; }

  int getVarArgsFrameIndex() const { return VarArgsFrameIndex; }
  void setVarArgsFrameIndex(int I) { VarArgsFrameIndex = I; }

  int64_t getVarArgsSaveSize() const { return VarArgsSaveSize; }
  void setVarArgsSaveSize(int64_t S) { VarArgsSaveSize = S; }
};

} // namespace llvm

#endif
