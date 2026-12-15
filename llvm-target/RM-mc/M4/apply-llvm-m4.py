#!/usr/bin/env python3
"""Apply the LLVM/lld side of the RM M4 (ELF relocation + lld) work.

Idempotent: each edit is keyed by a marker string that is only inserted once.
Run with the llvm-project root as the first argument (default cwd).
Usage: python3 apply-llvm-m4.py [llvm-project-root]
"""
import sys, pathlib

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()

def edit(rel, old, new, marker):
    p = root / rel
    s = p.read_text(encoding="utf-8")
    if marker in s:
        print(f"skip (already patched): {rel}")
        return
    if old not in s:
        raise SystemExit(f"ERROR: anchor not found in {rel}: {old[:70]!r}")
    if s.count(old) != 1:
        raise SystemExit(f"ERROR: anchor not unique in {rel}")
    p.write_text(s.replace(old, new, 1), encoding="utf-8")
    print(f"patched: {rel}")

# --- 1. llvm/include/llvm/BinaryFormat/ELF.h: e_machine + relocation enum ---
edit("llvm/include/llvm/BinaryFormat/ELF.h",
     "  EM_LOONGARCH = 258,     // LoongArch\n};",
     "  EM_LOONGARCH = 258,     // LoongArch\n"
     "  EM_RM = 0xCD52,         // RISC-V MILO (RM): processor-specific (0x8000+) + 'RM'\n};",
     "EM_RM = 0xCD52")

edit("llvm/include/llvm/BinaryFormat/ELF.h",
     "// ELF Relocation types for Xtensa\nenum {",
     "// ELF Relocation types for RM\nenum {\n"
     "#include \"ELFRelocs/RM.def\"\n};\n\n"
     "// ELF Relocation types for Xtensa\nenum {",
     "ELFRelocs/RM.def")

# --- 2. llvm/lib/Object/ELF.cpp: relocation type names ---
edit("llvm/lib/Object/ELF.cpp",
     "  case ELF::EM_PPC:\n    switch (Type) {\n"
     "#include \"llvm/BinaryFormat/ELFRelocs/PowerPC.def\"",
     "  case ELF::EM_RM:\n    switch (Type) {\n"
     "#include \"llvm/BinaryFormat/ELFRelocs/RM.def\"\n"
     "    default:\n      break;\n    }\n    break;\n"
     "  case ELF::EM_PPC:\n    switch (Type) {\n"
     "#include \"llvm/BinaryFormat/ELFRelocs/PowerPC.def\"",
     "ELFRelocs/RM.def")

# --- 3. lld/ELF/Driver.cpp: emulation name + RELA for EM_RM ---
edit("lld/ELF/Driver.cpp",
     '          .Case("elf64lriscv", {ELF64LEKind, EM_RISCV})',
     '          .Case("elf64lriscv", {ELF64LEKind, EM_RISCV})\n'
     '          .Case("elf64rm", {ELF64LEKind, EM_RM})',
     '"elf64rm"')

edit("lld/ELF/Driver.cpp",
     "  bool rela = is_contained({EM_AARCH64, EM_AMDGPU, EM_HEXAGON, EM_LOONGARCH,\n"
     "                            EM_PPC, EM_PPC64, EM_RISCV, EM_S390, EM_X86_64},",
     "  bool rela = is_contained({EM_AARCH64, EM_AMDGPU, EM_HEXAGON, EM_LOONGARCH,\n"
     "                            EM_PPC, EM_PPC64, EM_RISCV, EM_RM, EM_S390,\n"
     "                            EM_X86_64},",
     "EM_RM, EM_S390")

# --- 4. lld/ELF/Target.h + Target.cpp: dispatch ---
edit("lld/ELF/Target.h",
     "void setRISCVTargetInfo(Ctx &);",
     "void setRISCVTargetInfo(Ctx &);\nvoid setRMTargetInfo(Ctx &);",
     "setRMTargetInfo(Ctx &);")

edit("lld/ELF/Target.cpp",
     "  case EM_RISCV:\n    return setRISCVTargetInfo(ctx);",
     "  case EM_RISCV:\n    return setRISCVTargetInfo(ctx);\n"
     "  case EM_RM:\n    return setRMTargetInfo(ctx);",
     "return setRMTargetInfo(ctx);")

# --- 5. llvm/include/llvm/Object/ELFObjectFile.h: arch + format name ---
edit("llvm/include/llvm/Object/ELFObjectFile.h",
     '    case ELF::EM_RISCV:\n      return (IsLittleEndian ? "elf64-littleriscv" : "elf64-bigriscv");',
     '    case ELF::EM_RISCV:\n      return (IsLittleEndian ? "elf64-littleriscv" : "elf64-bigriscv");\n'
     '    case ELF::EM_RM:\n      return "elf64-rm";',
     '"elf64-rm"')

edit("llvm/include/llvm/Object/ELFObjectFile.h",
     "  case ELF::EM_S390:\n    return Triple::systemz;",
     "  case ELF::EM_RM:\n    return Triple::rm;\n"
     "  case ELF::EM_S390:\n    return Triple::systemz;",
     "return Triple::rm;")

# --- 6. lld/ELF/CMakeLists.txt: compile Arch/RM.cpp ---
edit("lld/ELF/CMakeLists.txt",
     "  Arch/RISCV.cpp\n",
     "  Arch/RISCV.cpp\n  Arch/RM.cpp\n",
     "Arch/RM.cpp")

# --- 7. lld/ELF/InputSection.cpp: RM 用 TLS Variant 2（TLS 在 TP 下方）---
# musl 的 RM 移植用 !TLS_ABOVE_TP 布局：tp 指向 pthread 结构体，TLS 块在 tp
# 下方。这与 x86-64 的 Variant 2 相同；不加这个 case 会命中
# default: llvm_unreachable("unhandled ctx.arg.emachine")。
edit("lld/ELF/InputSection.cpp",
     "    // Variant 2.\n  case EM_HEXAGON:",
     "    // Variant 2.\n  case EM_RM:\n  case EM_HEXAGON:",
     "case EM_RM:\n  case EM_HEXAGON:")

print("OK: LLVM/lld M4 patch applied")