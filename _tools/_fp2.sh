#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p _tmp/fpbug
cat > _tmp/fpbug/s.ll <<'EOF'
define i32 @kmain() {
  %f = call float @llvm.fmuladd.f32(float 0x3FF8000000000000, float 1.500000e+00, float 2.000000e+00)
  %d = fpext float %f to double
  %r = fptosi double %d to i32
  ret i32 %r
}
declare float @llvm.fmuladd.f32(float, float, float)
EOF
cat > _tmp/fpbug/e.ll <<'EOF'
define i32 @kmain() {
  %d = fpext float 1.500000e+00 to double
  %r = fptosi double %d to i32
  ret i32 %r
}
EOF
echo "=== simple fpext:"; $B/llc -mtriple=rm -O2 _tmp/fpbug/e.ll -o - 2>&1 | sed -n '/kmain/,/Lfunc_end/p'
echo "=== fpext of fadd result:"
cat > _tmp/fpbug/f.ll <<'EOF'
define i32 @kmain(float %a) {
  %s = fadd float %a, 1.000000e+00
  %d = fpext float %s to double
  %r = fptosi double %d to i32
  ret i32 %r
}
EOF
$B/llc -mtriple=rm -O2 _tmp/fpbug/f.ll -o - 2>&1 | sed -n '/kmain/,/Lfunc_end/p'