#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/tmp/sqrtmin; mkdir -p $D
cat > $D/t1.ll <<'EOF'
declare float @llvm.fmuladd.f32(float, float, float)
define float @f1(float %x) {
entry:
  %neg = fneg float %x
  %fma = tail call float @llvm.fmuladd.f32(float %neg, float %x, float %x)
  ret float %fma
}
EOF
cat > $D/t2.ll <<'EOF'
define float @f2(float %x, i1 %c) {
entry:
  %neg = fneg float %x
  %sel = select i1 %c, float %neg, float %x
  ret float %sel
}
EOF
cat > $D/t3.ll <<'EOF'
declare float @llvm.fmuladd.f32(float, float, float)
define float @f3(float %x) {
entry:
  %neg = fneg float %x
  %fma = tail call float @llvm.fmuladd.f32(float %neg, float %x, float %x)
  %cmp = fcmp olt float %fma, 0.000000e+00
  %neg2 = fneg float %fma
  %sel = select i1 %cmp, float %neg2, float %fma
  ret float %sel
}
EOF
for f in t1 t2 t3; do
  echo "=== $f"
  for o in O0 O1 O2; do
    $B/llc -mtriple=rm -$o -filetype=obj $D/$f.ll -o $D/$f-$o.o >$D/$f-$o.log 2>&1
    echo "  $o rc=$?"
  done
done