#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
cat > $D/load_i1.ll <<'EOF'
@g = internal global i1 false, align 4
define i32 @f() {
entry:
  %v = load i1, ptr @g, align 4
  %r = uitofp i1 %v to float
  %c = fcmp ugt float %r, 1.000000e-05
  br i1 %c, label %a, label %b
a:
  ret i32 1
b:
  ret i32 0
}
EOF
for o in O0 O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj $D/load_i1.ll -o /dev/null >/dev/null 2>&1
  echo "load_i1 $o rc=$?"
done