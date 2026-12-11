#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llc -mtriple=rm -O2 -filetype=obj _tmp/lmsbis/kmonly.ll -o /dev/null 2>&1 | grep -oE "^[0-9]+ +llc +0x[0-9a-f]+" | head -12 > _tmp/bt.txt
cat _tmp/bt.txt
echo "=== addr2line:"
while read -r n _ addr; do
  [ -n "$addr" ] || continue
  line=$(addr2line -e $B -f -C $addr 2>/dev/null | tr '\n' ' ')
  echo "$n $addr -> $line"
done < _tmp/bt.txt