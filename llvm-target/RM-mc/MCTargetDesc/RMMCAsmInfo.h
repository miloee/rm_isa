//===- RMMCAsmInfo.h - RM Asm Info ------------------------*- C++ -*-===//

#ifndef LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCASMINFO_H
#define LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCASMINFO_H

#include "llvm/MC/MCAsmInfoELF.h"

namespace llvm {
class Triple;

class RMMCAsmInfo : public MCAsmInfoELF {
public:
  explicit RMMCAsmInfo(const Triple &TT, const MCTargetOptions &Options);
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMMCASMINFO_H
