#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/fpbug
cat > $D/g.ll <<'EOF'
define i32 @kmain(ptr %p, double %s) {
  %v = load float, ptr %p, align 4
  %d = fpext float %v to double
  %s2 = fadd double %s, %d
  %r = fptosi double %s2 to i32
  ret i32 %r
}
EOF
echo "=== fpext(load) -> fadd:"; $B/llc -mtriple=rm -O2 $D/g.ll -o - 2>&1 | sed -n '/kmain/,/Lfunc_end/p'
cat > $D/h.ll <<'EOF'
define i32 @kmain(ptr %p) {
  %v = load float, ptr %p, align 4
  %d = fpext float %v to double
  %r = fptosi double %d to i32
  ret i32 %r
}
EOF
echo "=== fpext(load) 直接转:"; $B/llc -mtriple=rm -O2 $D/h.ll -o - 2>&1 | sed -n '/kmain/,/Lfunc_end/p'