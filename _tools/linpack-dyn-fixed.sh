#!/bin/bash
# LINPACK 动态对比（固定工作量 + no-op runtime，两侧同源同 -O2）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
P=$ROOT/benchmarks/linpack/port_rm
STUBS=$ROOT/benchmarks/stubs
D=$ROOT/_tmp/lp-dyn3
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D/log"

python3 - "$P/linpack_rm.c" "$D/linpack_fixed.c" <<'PY'
import sys
src = open(sys.argv[1]).read()
old = "    while (linpack(nreps,arsize)<10.)\n        nreps*=2;"
new = "    linpack(nreps,arsize);   /* 固定工作量 */"
assert old in src
open(sys.argv[2], "w").write(src.replace(old, new, 1))
PY

BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'
"$CLANG" $BASE -O2 -isystem "$STUBS" -I"$P" -o "$D/linpack.ll" "$D/linpack_fixed.c" || exit 1
"$CLANG" -O2 -fno-builtin -S -emit-llvm "$ROOT/_tools/bench-noop-runtime.c" -o "$D/rt.rm.ll" || exit 1
"$CLANG" -O2 -fno-builtin -mabi=lp64d -S -emit-llvm "$ROOT/_tools/bench-noop-runtime.c" -o "$D/rt.rv.ll" || exit 1

printf '.text\n.globl _start\n_start:\n  li sp, 0x80000\n  bl main\n  li r28, 93\n  ecall\n' > "$D/start.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start.s" -o "$D/start.o" || exit 1
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/linpack.ll" -o "$D/lp.rm.o" || exit 1
"$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/rt.rm.ll" -o "$D/rt.rm.o" || exit 1
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/linpack.rm.elf" "$D/start.o" "$D/rt.rm.o" "$D/lp.rm.o" || exit 1

"$BIN/llvm-mc" -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj "$ROOT/_tools/rvbench/start.s" -o "$D/start.rv.o" || exit 1
"$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$D/linpack.ll" -o "$D/lp.rv.o" || exit 1
"$BIN/llc" -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 -filetype=obj "$D/rt.rv.ll" -o "$D/rt.rv.o" || exit 1
"$BIN/ld.lld" -m elf64lriscv -T "$ROOT/_tools/rvbench/rv.ld" -o "$D/linpack.rv.elf" "$D/start.rv.o" "$D/rt.rv.o" "$D/lp.rv.o" || exit 1

echo "--- RM"
timeout 120 "$RMSIM" --elf "$D/linpack.rm.elf" --stats >/dev/null 2>"$D/log/rm.stat"; echo "rmsim rc=$?"
grep -o "steps=[0-9]*  branches=[0-9]*  condbr=[0-9]*  taken=[0-9]*  jumps=[0-9]*" "$D/log/rm.stat" | head -1

echo "--- RV"
th=$("$BIN/llvm-readobj" --symbols "$D/linpack.rv.elf" 2>/dev/null | awk '/Name: tohost/{n=1} n&&/Value:/{print $2; exit}')
timeout 300 "$SPIKE" --isa=rv64gc --log-commits --log="$D/log/rv.log" "$D/linpack.rv.elf" >/dev/null 2>&1; echo "spike rc=$?"
python3 "$ROOT/_tools/rv-log-count.py" "--tohost=$th" "$D/log/rv.log"
