//===- RMFixupKinds.h - RM Fixups -------------------------*- C++ -*-===//

#ifndef LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
#define LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H

#include "llvm/MC/MCFixup.h"

namespace llvm {
namespace RM {
enum Fixups {
  // PC-relative control-transfer targets (encoding spec v1.3.1):
  //   BRANCH/BT  off12[15:4] = (S + A - P) / 4
  //   JAL        off21[24:4] = (S + A - P) / 4
  fixup_rm_pcrel_12 = FirstTargetFixupKind,
  fixup_rm_pcrel_21,
  fixup_rm_invalid, // sentinel, not a real fixup
  NumTargetFixupKinds = fixup_rm_invalid - FirstTargetFixupKind
};
} // namespace RM
} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
