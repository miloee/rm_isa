#!/usr/bin/env python3
import re, sys

h = "/home/milo/rvv-alt/llvm-project/llvm/include/llvm/TargetParser/Triple.h"
cpp = "/home/milo/rvv-alt/llvm-project/llvm/lib/TargetParser/Triple.cpp"

s = open(h).read()
if "RM (RISC-V MILO)" not in s:
    old = "    ve,             // NEC SX-Aurora Vector Engine\n    LastArchType = ve\n"
    new = "    ve,             // NEC SX-Aurora Vector Engine\n    rm,             // RM (RISC-V MILO) 64-bit\n    LastArchType = rm\n"
    if old not in s:
        print("ERR: Triple.h anchor"); sys.exit(1)
    open(h, "w").write(s.replace(old, new))
    print("Triple.h patched")
else:
    print("Triple.h already patched")

s = open(cpp).read()
if 'return "rm";' in s:
    print("Triple.cpp already patched"); sys.exit(0)

def rep(old, new, cnt=1, label=""):
    global s
    if old not in s:
        print("ERR anchor:", label); sys.exit(1)
    s = s.replace(old, new, cnt)
    print("patched:", label)

def insert_after_func_switch(func_sig, inject, label):
    global s
    i = s.find(func_sig)
    if i < 0:
        print("ERR func:", label); sys.exit(1)
    j = s.find("switch (getArch()) {\n", i)
    if j < 0:
        j = s.find("switch (Arch) {\n", i)
    if j < 0:
        print("ERR switch:", label); sys.exit(1)
    k = s.find("\n", j) + 1
    s = s[:k] + inject + s[k:]
    print("patched:", label)

rep('  case lanai:\n    return "lanai";\n', '  case lanai:\n    return "lanai";\n  case rm:\n    return "rm";\n', 2, "arch name/prefix")
rep('.Case("lanai", lanai)', '.Case("lanai", lanai)\n      .Case("rm", rm)', 1, "llvm name")
rep('.Case("lanai", Triple::lanai)', '.Case("lanai", Triple::lanai)\n          .Case("rm", Triple::rm)', 1, "parse arch")
insert_after_func_switch("static Triple::ObjectFormatType getDefaultFormat", "  case Triple::rm:\n    return Triple::ELF;\n", "default format")
rep("  case llvm::Triple::riscv64:\n  case llvm::Triple::riscv64be:\n", "  case llvm::Triple::riscv64:\n  case llvm::Triple::riscv64be:\n  case llvm::Triple::rm:\n", 1, "pointer width")
insert_after_func_switch("Triple Triple::get32BitArchVariant() const", "  case Triple::rm:\n    T.setArch(UnknownArch);\n    break;\n", "32bit variant")
insert_after_func_switch("Triple Triple::get64BitArchVariant() const", "  case Triple::rm:\n    break;\n", "64bit variant")
insert_after_func_switch("ExceptionHandling Triple::getDefaultExceptionHandling() const", "  case Triple::rm:\n    return ExceptionHandling::DwarfCFI;\n", "exception handling")

open(cpp, "w").write(s)
print("Triple.cpp patched")
