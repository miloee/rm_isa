#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
LOG=/mnt/d/dsh_workspace/_tmp/lms-crash.log
for addr in $(grep -oE "0x[0-9a-f]+" $LOG | head -20); do
  echo -n "$addr ",
  $BIN/llvm-symbolizer --obj=$BIN/llc $addr 2>/dev/null | head -2 | tr "\n" " ",
  echo,
done
