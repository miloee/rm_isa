#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/lp-dyn3
ls $D/*.s 2>/dev/null | head; ls $D/*rm*  2>/dev/null | head
# 找 RM 侧 start 和 rt
ls _tmp/cmpbench/start.rm.o _tmp/cmpbench/rt.rm.o 2>/dev/null