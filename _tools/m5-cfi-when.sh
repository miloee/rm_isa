#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$BIN/llc" -mtriple=rm -O1 -print-after-all -o /dev/null /mnt/d/dsh_workspace/_tmp/csuite-opt/t5_rec.ll 2>/tmp/all.mir >/dev/null
n=$(grep -n 'CFI_INSTRUCTION' /tmp/all.mir | head -1 | cut -d: -f1)
echo "first CFI at line $n"
sed -n "$((n-40)),$((n+3))p" /tmp/all.mir | grep -E '^# After|CFI_INSTRUCTION|Machine code for function' | tail -10
echo '--- last pass headers'; grep -n '^# After' /tmp/all.mir | tail -5
