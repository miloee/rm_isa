#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
nm -n $B > _tmp/llc.nm 2>/dev/null
wc -l _tmp/llc.nm
head -2 _tmp/llc.nm