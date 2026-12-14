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

# 3a) long double = double（RM 没有原生 f128；否则 printf 要软浮点 __*tf2 辅助）
shutil.copyfile(here / "musl" / "arch-rm-bits" / "float.h", arch_rm / "bits" / "float.h")
print("installed arch/rm/bits/float.h (long double = double)")

# 3c) 信号帧 mcontext：统一寄存器文件的 64 个 GPR + PC（不再沿用 riscv64 的
#     gregs[32] + FP 状态布局）。信号投递由内核实现，这里只固定 ABI 布局。
shutil.copyfile(here / "musl" / "arch-rm-bits" / "signal.h", arch_rm / "bits" / "signal.h")
print("installed arch/rm/bits/signal.h (mcontext = 64 GPR + pc)")

# 3b) include/elf.h：补 R_RM_* 重定位类型（musl 的 dynlink.h/IS_RELATIVE 要用）。
#     musl 的 elf.h 是按目标条件定义重定位常量的，没有 rm 分支。
ELF_BLOCK = (
    "#define R_RM_NONE               0\n"
    "#define R_RM_PCREL_12           1\n"
    "#define R_RM_PCREL_21           2\n"
    "#define R_RM_PCREL_15           3\n"
    "#define R_RM_32                 4\n"
    "#define R_RM_64                 5\n"
    "#define R_RM_ADDR               6\n"
    "#define R_RM_PCREL_ADDR         7\n"
    "#define R_RM_PCREL_32           8\n"
    "#define R_RM_RELATIVE           9\n"
    "#define R_RM_GLOB_DAT          10\n"
    "#define R_RM_JUMP_SLOT         11\n"
    "#define R_RM_IRELATIVE         12\n"
    "#define R_RM_TLS_TPREL         13\n"
    "#define R_RM_TLS_DTPMOD64      14\n"
    "#define R_RM_TLS_DTPREL64      15\n"
    "#define R_RM_GOT_PCREL         16\n"
    "\n"
)
elf_h = src / "include" / "elf.h"
es = elf_h.read_text(encoding="utf-8")
import re as _re
es = _re.sub(r"#define R_RM_[A-Z0-9_]+\s+\d+\n", "", es)
anchor = "#define R_BPF_NONE\t\t0"
if anchor not in es:
    raise SystemExit("ERROR: include/elf.h anchor not found")
elf_h.write_text(es.replace(anchor, ELF_BLOCK + anchor, 1), encoding="utf-8")
print("patched include/elf.h: R_RM_* (0..16)")

# 4) 无 tp 时的主线程 pthread 结构体（Makefile 的 ARCH_GLOBS 会自动收 src/thread/rm/*.c）
thr = src / "src" / "thread" / "rm"
thr.mkdir(parents=True, exist_ok=True)
shutil.copyfile(here / "musl" / "src-thread-rm-tp.c", thr / "tp.c")
print("installed src/thread/rm/tp.c")
# __set_thread_area：设 r17=tp。不提供的话会用通用 C 版返回 -ENOSYS，
# __init_tp 失败 → a_crash()（写地址 0）；rmsim 映射了地址 0 所以看不出，
# 真内核上会启动即崩。
shutil.copyfile(here / "musl" / "src-thread-rm-set-thread-area.s",
                thr / "__set_thread_area.s")
print("installed src/thread/rm/__set_thread_area.s")

# 6) 各目录的 arch 汇编/C（setjmp、syscall_cp、clone、signal、vfork、ldso、complex）
#    共享库链接会拉入全部对象，这些 arch 文件必须齐；缺一个就 undefined。
src_root = src / "src"
arch_src_root = here / "musl" / "arch-rm-src"
for sub in sorted(arch_src_root.iterdir()):
    if not sub.is_dir():
        continue
    dst = src_root / sub.name / "rm"
    dst.mkdir(parents=True, exist_ok=True)
    for f in sorted(sub.iterdir()):
        shutil.copyfile(f, dst / f.name)
        print(f"installed src/{sub.name}/rm/{f.name}")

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

# 7) bits/syscall.h.in：去掉 riscv 专属的 syscall（riscv_flush_icache 等），
#    否则 src/linux/cache.c 会引用 __vdsosym，而 RM 没有 VDSO。
syscall_in = arch_rm / "bits" / "syscall.h.in"
sc = syscall_in.read_text(encoding="utf-8")
if "riscv" in sc:
    sc = "\n".join(l for l in sc.splitlines()
                   if "riscv" not in l.lower() and "__NR_sysriscv" not in l) + "\n"
    syscall_in.write_text(sc, encoding="utf-8")
    print("cleaned arch/rm/bits/syscall.h.in (removed riscv-only syscalls)")
else:
    print("arch/rm/bits/syscall.h.in already clean")

print("== musl RM port installed ==")