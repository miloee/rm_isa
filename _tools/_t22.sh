#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
for f in _tmp/cmpbench/dhrystone.rm.elf _tmp/cmpbench/dhrystone.rv.elf; do
  echo "=== $f"
  $B/llvm-objdump -t "$f" 2>/dev/null | grep -E "strcmp|strcpy|strlen|Proc_2|Func_2" | head -8
done
