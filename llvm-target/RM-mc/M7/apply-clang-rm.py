#!/usr/bin/env python3
"""Wire the RM TargetInfo into clang (driver integration).

Idempotent: keyed by marker strings.

Usage: python3 apply-clang-rm.py [llvm-project-root]
"""
import sys, pathlib, shutil

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
clang = root / "clang"
here = pathlib.Path(__file__).resolve().parent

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

# --- 0. copy the TargetInfo sources into clang/lib/Basic/Targets/ ---
for name in ("RM.h", "RM.cpp"):
    src = here / "clang" / name
    dst = clang / "lib" / "Basic" / "Targets" / name
    if not src.exists():
        raise SystemExit(f"ERROR: missing {src}")
    shutil.copyfile(src, dst)
    print(f"copied: clang/lib/Basic/Targets/{name}")

# --- 1. clang/lib/Basic/Targets.cpp: include ---
edit("clang/lib/Basic/Targets.cpp",
     '#include "Targets/RISCV.h"',
     '#include "Targets/RISCV.h"\n#include "Targets/RM.h"',
     '#include "Targets/RM.h"')

# --- 2. clang/lib/Basic/Targets.cpp: arch dispatch case ---
RM_CASE = (
    "  case llvm::Triple::rm:\n"
    "    switch (os) {\n"
    "    case llvm::Triple::Linux:\n"
    "      return std::make_unique<LinuxTargetInfo<RMTargetInfo>>(Triple, Opts);\n"
    "    default:\n"
    "      return std::make_unique<RMTargetInfo>(Triple, Opts);\n"
    "    }\n\n"
)
edit("clang/lib/Basic/Targets.cpp",
     "  case llvm::Triple::aarch64_32:",
     RM_CASE + "  case llvm::Triple::aarch64_32:",
     "case llvm::Triple::rm:")

# --- 3. clang/lib/Basic/CMakeLists.txt: build the new .cpp ---
edit("clang/lib/Basic/CMakeLists.txt",
     "  Targets/RISCV.cpp",
     "  Targets/RISCV.cpp\n  Targets/RM.cpp",
     "Targets/RM.cpp")

# --- 4. clang/lib/CodeGen: RM ABIInfo (Targets/RM.cpp) ---
# 结构体/聚合 ABI：<=16B 走 2 个寄存器，>16B 按引用（sret/byval），见
# docs/RM-ABI-v1.md §3 与 docs/RM-ABI-对比评审.md §3。
shutil.copyfile(here / "clang" / "RMCodeGen.cpp",
                clang / "lib" / "CodeGen" / "Targets" / "RM.cpp")
print("copied: clang/lib/CodeGen/Targets/RM.cpp")

edit("clang/lib/CodeGen/CMakeLists.txt",
     "  Targets/RISCV.cpp",
     "  Targets/RISCV.cpp\n  Targets/RM.cpp",
     "Targets/RM.cpp")

edit("clang/lib/CodeGen/TargetInfo.h",
     "std::unique_ptr<TargetCodeGenInfo>\ncreateDefaultTargetCodeGenInfo(CodeGenModule &CGM);",
     "std::unique_ptr<TargetCodeGenInfo>\ncreateDefaultTargetCodeGenInfo(CodeGenModule &CGM);\n\n"
     "std::unique_ptr<TargetCodeGenInfo>\ncreateRMTargetCodeGenInfo(CodeGenModule &CGM);",
     "createRMTargetCodeGenInfo")

edit("clang/lib/CodeGen/CodeGenModule.cpp",
     "  switch (Triple.getArch()) {\n  default:\n    return createDefaultTargetCodeGenInfo(CGM);\n",
     "  switch (Triple.getArch()) {\n  default:\n    return createDefaultTargetCodeGenInfo(CGM);\n\n"
     "  case llvm::Triple::rm:\n    return createRMTargetCodeGenInfo(CGM);\n",
     "createRMTargetCodeGenInfo")

print("== clang RM TargetInfo wired in ==")
