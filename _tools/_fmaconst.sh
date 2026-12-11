#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/sqrtmin; mkdir -p $D
cat > $D/fma_const.ll <<'EOF'
declare float @llvm.fmuladd.f32(float, float, float)
define float @fma_const(float %x, float %y) {
entry:
  %r = tail call float @llvm.fmuladd.f32(float %x, float %y, float 1.200000e+01)
  ret float %r
}
EOF
cat > $D/fma_reg.ll <<'EOF'
declare float @llvm.fmuladd.f32(float, float, float)
define float @fma_reg(float %x, float %y, float %z) {
entry:
  %r = tail call float @llvm.fmuladd.f32(float %x, float %y, float %z)
  ret float %r
}
EOF
echo -n "fma with constant addend: "; $B/llc -mtriple=rm -O2 -filetype=obj $D/fma_const.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
echo -n "fma with register addend: "; $B/llc -mtriple=rm -O2 -filetype=obj $D/fma_reg.ll -o /dev/null >/dev/null 2>&1; echo rc=$?