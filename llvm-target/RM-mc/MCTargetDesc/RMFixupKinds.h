//===- RMFixupKinds.h - RM Fixups -------------------------*- C++ -*-===//
//
// RM ELF relocation model (M4, encoding spec v1.3.1).
//
// Control transfers are PC-relative and word-scaled:
//   BRANCH/BT  off12[15:4] = (S + A - P) / 4
//   JAL        off21[24:4] = (S + A - P) / 4
//   JALR       imm15[18:4] = (S + A - P)          (defined, unused so far)
//
// Absolute or PC-relative symbol addresses are materialised as one fixed
// four-instruction sequence (12/16 bytes), because LU12I/AUIPC shift by 12 and
// the I-ALU immediate is only 11 bits:
//
//   auipc rd, hi            hi = (S + A - P + 2048) >> 12   (P = auipc address)
//   addi  rd, rd, lo1       lo = (S + A - P) - (hi << 12) in [-2048, 2047]
//   addi  rd, rd, lo2       lo1 = lo / 3
//   addi  rd, rd, lo3       lo2 = (lo - lo1) / 2, lo3 = lo - lo1 - lo2
//
// Each chunk fits the signed 11-bit I-ALU immediate.  A single relocation on
// the first instruction carries the symbol; the linker patches the following
// three fixed instruction fields (offsets +4/+8/+12).  LU12I materialises an
// absolute address with the same layout (R_RM_ADDR); AUIPC the position
// independent form (R_RM_PCREL_ADDR).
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

  // Symbol address materialisation: first instruction (LU12I/AUIPC) carries
  // the relocation; the patch spans this instruction and the three following
  // ADDI instructions (16 bytes).
  fixup_rm_abs_addr,   // LU12I + 3 x ADDI absolute address
  fixup_rm_pcrel_addr, // AUIPC + 3 x ADDI PC-relative address

  fixup_rm_invalid, // sentinel, not a real fixup
  NumTargetFixupKinds = fixup_rm_invalid - FirstTargetFixupKind
};
} // namespace RM
} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H
