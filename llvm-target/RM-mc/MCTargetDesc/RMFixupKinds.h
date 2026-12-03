//===- RMFixupKinds.h - RM Fixups -------------------------*- C++ -*-===//
//
// RM ELF relocation model (M4, encoding spec v1.3.1).
//
// Control transfers are PC-relative and scaled by 4 (32-bit fixed-length
// instructions):
//   BRANCH/BT  off12[15:4] = (S + A - P) / 4
//   JAL        off21[24:4] = (S + A - P) / 4
//   JALR       imm15[18:4] = (S + A - P)          (defined, unused so far)
//
// Absolute symbol addresses are materialised in four instructions because the
// I-ALU immediate is only 11 bits wide and LU12I shifts by 12:
//
//   lu12i  rd, hi          hi = (S + A + 2048) >> 12      (18-bit signed)
//   addi   rd, rd, lo1     lo1 = lo / 3
//   addi   rd, rd, lo2     lo2 = (lo - lo1) / 2
//   addi   rd, rd, lo3     lo3 = lo - lo1 - lo2
//
// where lo = (S + A) - (hi << 12) is in [-2048, 2047], so each of lo1..lo3 is
// in [-683, 683] and therefore fits the signed 11-bit I-ALU immediate.  The
// three LO11 fixups carry the same symbol/addend; the relocation *type*
// selects which third of the residual the linker writes.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
#define LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H

#include "llvm/MC/MCFixup.h"

namespace llvm {
namespace RM {
enum Fixups {
  // PC-relative control-transfer targets (encoding spec v1.3.1).
  fixup_rm_pcrel_12 = FirstTargetFixupKind, // BRANCH/BT: off12 = disp / 4
  fixup_rm_pcrel_21,                        // JAL:       off21 = disp / 4
  fixup_rm_pcrel_15,                        // JALR:      imm15 = disp

  // Absolute symbol materialisation: lu12i hi + 3 x addi lo.
  fixup_rm_hi18,    // LU12I/AUIPC imm18 = (S + A + 2048) >> 12
  fixup_rm_lo11_1,  // ADDI imm11 = lo / 3
  fixup_rm_lo11_2,  // ADDI imm11 = (lo - lo1) / 2
  fixup_rm_lo11_3,  // ADDI imm11 = lo - lo1 - lo2

  fixup_rm_invalid, // sentinel, not a real fixup
  NumTargetFixupKinds = fixup_rm_invalid - FirstTargetFixupKind
};
} // namespace RM
} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
