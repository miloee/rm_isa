#!/bin/bash
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/linpack-dyn
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
cat > "$D/rw.s" <<'EOF'
.text
.globl rm_write
rm_write:
  mv a0, a2
  ret
EOF
"$BIN/llvm-mc" -triple=riscv64 -mattr=+m,+a,+f,+d,+c -filetype=obj "$D/rw.s" -o "$D/rw.rv.o" || exit 1
"$BIN/ld.lld" -m elf64lriscv -T "$ROOT/_tools/rvbench/rv.ld" -o "$D/linpack.rv.elf" \
  "$D/start.rv.o" "$D/rt.rv.o" "$D/rw.rv.o" "$D/linpack.rv.o" || exit 1
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/spike
th=$($BIN/llvm-readobj --symbols "$D/linpack.rv.elf" 2>/dev/null | awk '/Name: tohost/{n=1} n&&/Value:/{print $2; exit}')
timeout 900 "$SPIKE" --isa=rv64gc --log-commits --log="$D/log/linpack.rv.log" "$D/linpack.rv.elf" >/dev/null 2>&1
echo "spike rc=$? tohost=$th"
python3 "$ROOT/_tools/rv-log-count.py" "--tohost=$th" "$D/log/linpack.rv.log"
echo "--- RM:"
grep -o "steps=[0-9]*  branches=[0-9]*  condbr=[0-9]*  taken=[0-9]*  jumps=[0-9]*" "$D/log/linpack.rm.stat" | head -1
