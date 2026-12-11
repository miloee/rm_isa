#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/fpbug
cat > $D/p.ll <<'EOF'
define double @g(float %x) {
  %e = fpext float %x to double
  ret double %e
}
EOF
echo "=== fpext 直接返回:"; $B/llc -mtriple=rm -O2 $D/p.ll -o - 2>&1 | sed -n '/^g:/,/Lfunc_end/p'
cat > $D/q.ll <<'EOF'
define float @s(double %x) {
  %e = fptrunc double %x to float
  ret float %e
}
EOF
echo "=== fptrunc:"; $B/llc -mtriple=rm -O2 $D/q.ll -o - 2>&1 | sed -n '/^s:/,/Lfunc_end/p'
cat > $D/r.ll <<'EOF'
define i32 @t(ptr %p) {
  %v = load float, ptr %p, align 4
  %e = fpext float %v to double
  %r2 = fptosi double %e to i32
  ret i32 %r2
}
EOF
echo "=== 带 load:"; $B/llc -mtriple=rm -O2 $D/r.ll -o - 2>&1 | sed -n '/^t:/,/Lfunc_end/p'