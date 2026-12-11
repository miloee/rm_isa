#!/bin/bash
cd /mnt/d/dsh_workspace
D=_tmp/scimark2-llc
echo "=== math.ll fmuladd 数（现在）:"
grep -c "llvm.fmuladd" $D/math.ll
echo "=== FFT.ll:"
grep -c "llvm.fmuladd" $D/FFT.ll
echo "=== 各 kernel:"
for f in array Random FFT SOR LU MonteCarlo SparseCompRow math bench rt; do
  printf "%-14s %s
" "$f" "$(grep -c 'llvm.fmuladd' $D/$f.ll 2>/dev/null)"
done