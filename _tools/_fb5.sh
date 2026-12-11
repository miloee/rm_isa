#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llvm-objdump -d --triple=rm --start-address=0x12120 --stop-address=0x12190 $D/filterbank.elf 2>/dev/null | head -30