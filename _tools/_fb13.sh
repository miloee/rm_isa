#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
$B/llvm-objdump -d --triple=rm --start-address=0x11e80 --stop-address=0x11ed0 $D/filterbank.elf 2>/dev/null | sed -n '4,30p'