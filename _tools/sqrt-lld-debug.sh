#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/malardalen-llc
echo === objs ===
ls -la $D/sqrt*.o 2>/dev/null | head
echo === try lld ===
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
$BIN/ld.lld -m elf64rm -e _start -o /tmp/sqrt.elf $D/start.o $D/sys.o $D/rt.o $D/sqrt-sqrt.o $D/sqrt-runner.o 2>&1 | head -20
