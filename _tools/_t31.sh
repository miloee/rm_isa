#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
sz=$($B/llvm-objdump -t _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | awk '/ main$/ {print $5; exit}')
echo "main size=$sz"
start=0x80001154
end=$((start + 0x$sz))
printf "range %x-%x
" $start $end
$B/llvm-objdump -d --no-show-raw-insn --start-address=$start --stop-address=$end _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | grep -cE "^[[:space:]]*[0-9a-f]+:"
$B/llvm-objdump -d --no-show-raw-insn --start-address=$start --stop-address=$end _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | grep -oE "jal\s+0x[0-9a-f]+ <[^>]+>" | sort | uniq -c | sort -rn | head -8
