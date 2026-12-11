#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/tmp/sqrtmin; mkdir -p $D
cat > $D/t4.ll <<'EOF'
define float @f4(float %x, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %v = phi float [ %x, %entry ], [ %sel, %cont ]
  %neg = fneg float %v
  %cmp = fcmp olt float %v, 0.000000e+00
  %sel = select i1 %cmp, float %neg, float %v
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %cont
cont:
  br label %loop
exit:
  ret float %sel
}
EOF
for o in O0 O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj $D/t4.ll -o $D/t4-$o.o >$D/t4-$o.log 2>&1
  echo "t4 $o rc=$?"
done