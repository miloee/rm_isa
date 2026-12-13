#!/usr/bin/env python3
"""Register RM in LLVM's runtime-libcall table.

RuntimeLibcalls.td enumerates one SystemRuntimeLibrary per target.  An
architecture that is not listed gets *no* libcall implementations at all, so
getLibcallImpl() returns RTLIB::Unsupported for every libcall and
getExternalSymbol(LibcallImpl) builds a node from StringRef().data() -- i.e. a
null symbol name.  Selection then dies with

    RM ISel: cannot select node i64 = ExternalSymbol''

which is exactly what musl's src/aio/aio.c hit.

This adds an RM entry mirroring the RISC-V one: the default 64-bit set plus the
128-bit integer helpers (RM expands i128 inline, but having the names available
is harmless and matches how other 64-bit targets are described).

Idempotent.  Usage: python3 apply-libcalls-rm.py [llvm-project-root]
"""
import sys, pathlib

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
p = root / "llvm" / "include" / "llvm" / "IR" / "RuntimeLibcalls.td"

s = p.read_text(encoding="utf-8")
if "isRM : RuntimeLibcallPredicate" in s:
    print("skip (already patched): RuntimeLibcalls.td")
    raise SystemExit(0)

anchor = """//===----------------------------------------------------------------------===//
// SPARC Runtime Libcalls
//===----------------------------------------------------------------------===//"""
if anchor not in s:
    raise SystemExit("ERROR: SPARC section anchor not found in RuntimeLibcalls.td")

rm_section = """//===----------------------------------------------------------------------===//
// RM (RISC-V MILO) Runtime Libcalls
//===----------------------------------------------------------------------===//

// RM 没有独立的 FP 寄存器文件、i128 由后端内联展开，所以除了默认 64 位集合
// 之外的额外要求只有 Int128 的辅助函数名。这里必须显式登记：RuntimeLibcalls.td
// 是逐目标枚举的，未列出的架构拿不到任何 libcall 实现，getLibcallImpl() 会
// 一律返回 Unsupported，进而让 getExternalSymbol 造出空名符号。
def isRM : RuntimeLibcallPredicate<"TT.getArch() == Triple::rm">;

def RMSystemLibrary
    : SystemRuntimeLibrary<isRM,
      (add DefaultRuntimeLibcallImpls,
           LibcallImpls<(add Int128RTLibcalls), isRM>,
           DefaultStackProtector,
           DefaultSafeStackGlobals)>;

""" + anchor

s = s.replace(anchor, rm_section, 1)
p.write_text(s, encoding="utf-8")
print("patched: RuntimeLibcalls.td (RM SystemRuntimeLibrary)")
