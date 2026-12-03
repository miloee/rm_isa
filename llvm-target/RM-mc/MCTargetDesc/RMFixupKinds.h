//===- RMFixupKinds.h - RM Fixups -------------------------*- C++ -*-===//

#ifndef LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
#define LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H

#include "llvm/MC/MCFixup.h"

namespace llvm {
namespace RM {
enum Fixups {
  // PC 相对分支目标：disp = S + A - P，编码时右移 2 位填入指令字段。
  fixup_rm_pcrel_13 = FirstTargetFixupKind, // B2/BT/JIRL: off13 << 2，位 19:7
  fixup_rm_pcrel_19,                        // B1: off19 << 2，位 25:7
  fixup_rm_pcrel_25,                        // B/BL: off25 << 2，位 31:7
  fixup_rm_invalid,                         // 哨兵（不是有效 fixup）
  NumTargetFixupKinds = fixup_rm_invalid - FirstTargetFixupKind
};
} // namespace RM
} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
