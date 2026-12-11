#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/sqrtmin; mkdir -p $D
cat > $D/v1d.ll <<'EOF'
define double @v1d(double %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %v = phi double [ %x, %entry ], [ %sel, %cont ]
  %cmp = fcmp olt double %v, 0.000000e+00
  %sel = select i1 %cmp, double %x, double %v
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %cont
cont: br label %loop
exit: ret double %sel
}
EOF
echo -n "f64 select in loop: "; $B/llc -mtriple=rm -O1 -filetype=obj $D/v1d.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
echo -n "f32 select in loop: "; $B/llc -mtriple=rm -O1 -filetype=obj $D/v1.ll -o /dev/null >/dev/null 2>&1; echo rc=$?