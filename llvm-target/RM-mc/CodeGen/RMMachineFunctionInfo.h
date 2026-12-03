//===- RMMachineFunctionInfo.h - RM Machine Function Info ---*- C++ -*-===//

#ifndef LLVM_LIB_TARGET_RM_RMMACHINEFUNCTIONINFO_H
#define LLVM_LIB_TARGET_RM_RMMACHINEFUNCTIONINFO_H

#include "llvm/CodeGen/MachineFunction.h"

namespace llvm {

class RMMachineFunctionInfo : public MachineFunctionInfo {
  int RARegSaveIndex = -1;

public:
  int getRARegSaveIndex() const { return RARegSaveIndex; }
  void setRARegSaveIndex(int I) { RARegSaveIndex = I; }
};

} // namespace llvm

#endif
