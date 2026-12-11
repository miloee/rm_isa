#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/sqrtmin; rm -rf $D; mkdir -p $D
cat > $D/v1.ll <<'EOF'
define float @v1(float %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %v = phi float [ %x, %entry ], [ %sel, %cont ]
  %cmp = fcmp olt float %v, 0.000000e+00
  %sel = select i1 %cmp, float %x, float %v
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %cont
cont: br label %loop
exit: ret float %sel
}
EOF
echo "--- with fold"
$B/llc -mtriple=rm -O1 -filetype=obj $D/v1.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
echo "--- without fold"
RM_NO_CSELFOLD=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/v1.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
echo "--- sqrt without fold"
RM_NO_CSELFOLD=1 $B/llc -mtriple=rm -O1 -filetype=obj _tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
echo "--- sqrt with fold"
$B/llc -mtriple=rm -O1 -filetype=obj _tmp/malardalen-llc/sqrt-sqrt_fabsfix.ll -o /dev/null >/dev/null 2>&1; echo rc=$?