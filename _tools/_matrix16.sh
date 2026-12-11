#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/tacle-llc
grep -n "matrix1_return\|matrix1_main\|matrix1_init" $D/matrix1-matrix1.ll | head -10
echo "=== attributes:"
grep -nE "^attributes #" $D/matrix1-matrix1.ll | head -8
echo "=== kmain attr:"
grep -E "^define.*@kmain" $D/matrix1-matrix1.ll