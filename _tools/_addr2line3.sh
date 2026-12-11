#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
base=0x555555554000
echo "=== addr2line with PIE base subtracted:"
while read -r n _ addr; do
  [ -n "$addr" ] || continue
  off=$(printf '0x%x' $(( addr - base )))
  line=$(addr2line -e $B -f -C "$off" 2>/dev/null | tr '\n' ' ')
  echo "$n $off -> $line"
done < _tmp/bt2.txt