#!/usr/bin/env python3
"""Install the RM (RISC-V MILO) port into a musl source tree.

Creates arch/rm/ from arch/riscv64/ (generic bits are shared), then overwrites
the architecture-specific files with RM versions, and finally teaches
configure to map an rm* target triple to ARCH=rm.

Idempotent.  Usage: python3 install-musl-rm.py [musl-src]
"""
import sys, pathlib, shutil

src = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "third_party/musl-1.2.5").resolve()
here = pathlib.Path(__file__).resolve().parent
arch_rm = src / "arch" / "rm"
arch_riscv = src / "arch" / "riscv64"

if not arch_riscv.is_dir():
    raise SystemExit(f"ERROR: {arch_riscv} not found")

# 1) 先整体复制 riscv64 的 bits（大部分是通用的 64 位 Linux 布局）
if not arch_rm.is_dir():
    shutil.copytree(arch_riscv, arch_rm)
    print("created arch/rm from arch/riscv64")
else:
    print("arch/rm already exists")

# 2) 用 RM 版本覆盖架构相关文件
for f in sorted(here.joinpath("musl", "arch-rm").iterdir()):
    if f.is_file():
        shutil.copyfile(f, arch_rm / f.name)
        print(f"installed arch/rm/{f.name}")

# 3) setjmp 保存区：RM 的 callee-saved 是 r18(sp)、r8-r14、r19、r29-r36，
#    加上 ra=r16，留 32 个 ulong 足够。
(arch_rm / "bits" / "setjmp.h").write_text("typedef unsigned long __jmp_buf[32];\n", encoding="utf-8")
print("installed arch/rm/bits/setjmp.h")

# 4) 无 tp 时的主线程 pthread 结构体（Makefile 的 ARCH_GLOBS 会自动收 src/thread/rm/*.c）
thr = src / "src" / "thread" / "rm"
thr.mkdir(parents=True, exist_ok=True)
shutil.copyfile(here / "musl" / "src-thread-rm-tp.c", thr / "tp.c")
print("installed src/thread/rm/tp.c")

# 5) configure: 加 rm -> ARCH=rm 映射
cfg = src / "configure"
s = cfg.read_text(encoding="utf-8")
if "ARCH=rm" not in s:
    anchor = "riscv64*) ARCH=riscv64 ;;"
    if anchor not in s:
        raise SystemExit("ERROR: configure anchor not found")
    s = s.replace(anchor, anchor + "\nrm*) ARCH=rm ;;", 1)
    cfg.write_text(s, encoding="utf-8")
    print("patched configure: rm*) ARCH=rm")
else:
    print("configure already patched")

print("== musl RM port installed ==")