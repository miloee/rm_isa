//===-- RMFixupKinds.h - RM Specific Fixup Entries --------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
#define LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H

#include "llvm/MC/MCFixup.h"

namespace llvm {
namespace RM {
// Although most of the current fixup types reflect a unique relocation
// one can have multiple fixup types for a given relocation and thus need
// to be uniquely named.
//
// This table *must* be in the save order of
// MCFixupKindInfo Infos[RM::NumTargetFixupKinds]
// in RMAsmBackend.cpp.
//
enum Fixups {
  // Results in R_RM_NONE
  FIXUP_RM_NONE = FirstTargetFixupKind,

  FIXUP_RM_21,   // 21-bit symbol relocation
  FIXUP_RM_21_F, // 21-bit symbol relocation, last two bits masked to 0
  FIXUP_RM_25,   // 25-bit branch targets
  FIXUP_RM_32,   // general 32-bit relocation
  FIXUP_RM_HI16, // upper 16-bits of a symbolic relocation
  FIXUP_RM_LO16, // lower 16-bits of a symbolic relocation

  // Marker
  LastTargetFixupKind,
  NumTargetFixupKinds = LastTargetFixupKind - FirstTargetFixupKind
};
} // namespace RM
} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
