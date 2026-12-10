#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "RV dhrystone 条件分支明细:"
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | grep -oE "^[[:space:]]*[0-9a-f]+:[[:space:]]+(c\.)?(beq|bne|blt|bge|bltu|bgeu|beqz|bnez|blez|bgez|bltz|bgtz)[a-z.]*" | awk '{print $2}' | sort | uniq -c | sort -rn | head -12
echo "--- RM dhrystone 条件分支明细:"
$B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rm.elf 2>/dev/null | grep -oE "^[[:space:]]*[0-9a-f]+:[[:space:]]+(beq|bne|blt|bge|bltu|bgeu|bt)" | awk '{print $2}' | sort | uniq -c | sort -rn | head -8
