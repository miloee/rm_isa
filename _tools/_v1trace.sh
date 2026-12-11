#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/tmp/sqrtmin; mkdir -p $D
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
RM_ISEL_TRACE=1 $B/llc -mtriple=rm -O1 -filetype=obj $D/v1.ll -o /dev/null 2>&1 | grep -vE "^SELECT op=[0-9]+ name=(EntryToken|Register)" | head -40