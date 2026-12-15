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
// three-instruction sequence (12 bytes), because LU12I/AUIPC shift by 12 and
// the I-ALU immediate is only 11 bits:
//
//   auipc rd, hi            hi = (S + A - P + 2048) >> 12   (P = auipc address)
//   addi  rd, rd, lo1       lo = (S + A - P) - (hi << 12) in [-2048, 2047]
//   addi  rd, rd, lo2       lo2 = lo - lo1
//
// Each chunk fits the signed 11-bit I-ALU immediate.  A single relocation on
// the first instruction carries the symbol; the linker patches the following
// two fixed instruction fields (offsets +4/+8).  LU12I materialises an
// absolute address with the same layout (R_RM_ADDR); AUIPC the position
// independent form (R_RM_PCREL_ADDR).
//
// lo == 2047 is the one residual that two 11-bit signed addends cannot form
// (their sum covers [-2048, 2046]); the second chunk is then emitted as
// "bseti rd, rd, 10" after "addi rd, rd, 1023".  The linker (and the MC
// assembler for assembler-resolved fixups) rewrites that full instruction word.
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
  // the relocation; the patch spans this instruction and the two following
  // ADDI instructions (12 bytes).
  fixup_rm_abs_addr,   // LU12I + 2 x ADDI absolute address
  fixup_rm_pcrel_addr, // AUIPC + 2 x ADDI PC-relative address

  // TLS local-exec: same LU12I + 2 x ADDI sequence, but the relocation value
  // is the TP-relative offset (R_RM_TLS_TPREL) instead of an address.  The
  // instruction is still LU12I; the emitter tags the MCInst with a flag so
  // that getUImm18() picks this fixup kind.
  fixup_rm_tls_tprel,

  // PIC: auipc + addi that materialises the GOT-slot address (R_RM_GOT_PCREL),
  // value = GOT(sym) - P.  Same 2-instruction patch as fixup_rm_pcrel_addr.
  fixup_rm_got_pcrel_addr,

  // TLS general-dynamic: AUIPC + ADDI materialising the GOT {mod,off} pair.
  fixup_rm_tls_gd_addr,

  // TLS initial-exec: AUIPC + ADDI materialising the GOT TP-offset slot.
  fixup_rm_tls_ie_addr,

  fixup_rm_invalid, // sentinel, not a real fixup
  NumTargetFixupKinds = fixup_rm_invalid - FirstTargetFixupKind
};
} // namespace RM
} // namespace llvm

#endif // LLVM_LIB_TARGET_RM_MCTARGETDESC_RMFIXUPKINDS_H