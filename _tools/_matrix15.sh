#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# kmain 的 IR
awk '/^define.*@kmain\(/{f=1} f{print} f&&/^}/{exit}' $D/matrix1-matrix1.ll | head -60