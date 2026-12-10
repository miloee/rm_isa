#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | awk '/<main>:/{f=1} f{print} f&&/^$/{c++; if(c>0 && NR>1 && $0=="" && n++>0) exit}' | grep -nE "strcpy|jal|call" | head -12
echo "--- 直接数 main 范围内的 jal 目标:"
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | awk '/<main>:/{f=1} /^$/{if(f)exit} f' | grep -oE "jal\s+0x[0-9a-f]+ <[^>]+>" | sort | uniq -c | head
