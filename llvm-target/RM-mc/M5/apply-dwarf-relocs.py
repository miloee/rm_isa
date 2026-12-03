#!/usr/bin/env python3
"""M5 DWARF/CFI support: teach llvm/lib/Object/RelocationResolver.cpp about RM relocations.

llvm-dwarfdump / llvm-objdump / llvm-readobj read debug and unwind sections through
the generic relocation resolver; without an RM entry relocation-bearing .debug_*
and .eh_frame data cannot be decoded (e.g. DWARF5 .debug_str_offsets uses R_RM_32
and .eh_frame pcrel encodings use R_RM_PCREL_32).

Idempotent, and additive: re-running after the ABI grows just adds the new cases.
"""
import sys, pathlib

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
p = root / "llvm/lib/Object/RelocationResolver.cpp"
s = p.read_text(encoding="utf-8")

if "supportsRM" not in s:
    anchor = "static bool supportsRISCV(uint64_t Type) {"
    assert s.count(anchor) == 1, "anchor for resolveRM not unique"
    fn = """static bool supportsRM(uint64_t Type) {
  switch (Type) {
  case ELF::R_RM_NONE:
  case ELF::R_RM_PCREL_12:
  case ELF::R_RM_PCREL_21:
  case ELF::R_RM_PCREL_15:
  case ELF::R_RM_PCREL_32:
  case ELF::R_RM_PCREL_ADDR:
  case ELF::R_RM_32:
  case ELF::R_RM_64:
  case ELF::R_RM_ADDR:
    return true;
  default:
    return false;
  }
}

static uint64_t resolveRM(uint64_t Type, uint64_t Offset, uint64_t S,
                          uint64_t LocData, int64_t Addend) {
  int64_t RA = Addend;
  switch (Type) {
  case ELF::R_RM_NONE:
    return LocData;
  case ELF::R_RM_PCREL_12:
    return (S + RA - Offset) & 0xFFF;
  case ELF::R_RM_PCREL_21:
    return (S + RA - Offset) & 0x1FFFFF;
  case ELF::R_RM_PCREL_15:
    return (S + RA - Offset) & 0x7FFF;
  case ELF::R_RM_PCREL_32:
    return (S + RA - Offset) & 0xFFFFFFFF;
  case ELF::R_RM_32:
    return (S + RA) & 0xFFFFFFFF;
  case ELF::R_RM_64:
    return S + RA;
  case ELF::R_RM_ADDR:
  case ELF::R_RM_PCREL_ADDR:
    return (S + RA) & 0xFFFFFFFF;
  }
  llvm_unreachable("Invalid relocation type");
}

""" + anchor
    s = s.replace(anchor, fn, 1)
    anchor2 = "      case Triple::riscv64:\n      case Triple::riscv64be:\n        return {supportsRISCV, resolveRISCV};"
    assert s.count(anchor2) == 1, "riscv64 switch anchor not unique"
    s = s.replace(anchor2, "      case Triple::rm:\n        return {supportsRM, resolveRM};\n" + anchor2, 1)
else:
    if "R_RM_PCREL_32" not in s:
        old = "  case ELF::R_RM_PCREL_15:\n    return (S + RA - Offset) & 0x7FFF;"
        assert s.count(old) == 1, "PCREL_15 resolver anchor not unique"
        s = s.replace(old, old + "\n  case ELF::R_RM_PCREL_32:\n    return (S + RA - Offset) & 0xFFFFFFFF;", 1)
    if "case ELF::R_RM_PCREL_32:\n  case ELF::R_RM_32:" not in s:
        old2 = "  case ELF::R_RM_PCREL_15:\n  case ELF::R_RM_32:"
        assert s.count(old2) == 1, "supportsRM PCREL_15 anchor not unique"
        s = s.replace(old2, "  case ELF::R_RM_PCREL_15:\n  case ELF::R_RM_PCREL_32:\n  case ELF::R_RM_32:", 1)
p.write_text(s, encoding="utf-8")
print("patched: llvm/lib/Object/RelocationResolver.cpp")
