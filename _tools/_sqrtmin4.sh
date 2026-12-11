#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/tmp/sqrtmin; mkdir -p $D
mk(){ cat > $D/v.ll; }
run(){ echo -n "$1 : "; $B/llc -mtriple=rm -O1 -filetype=obj $D/v.ll -o /dev/null >$D/v.log 2>&1; echo rc=$?; }
# V1: 无 fneg
mk <<'EOF'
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
run "V1 no-fneg"
# V2: i32 select 对照
mk <<'EOF'
define i32 @v2(i32 %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %v = phi i32 [ %x, %entry ], [ %sel, %cont ]
  %cmp = icmp slt i32 %v, 0
  %sel = select i1 %cmp, i32 %x, i32 %v
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %cont
cont: br label %loop
exit: ret i32 %sel
}
EOF
run "V2 i32-select"
# V3: 无 phi，select 在循环内
mk <<'EOF'
define float @v3(float %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %cmp = fcmp olt float %x, 0.000000e+00
  %sel = select i1 %cmp, float %x, float %x
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %cont
cont: br label %loop
exit: ret float %sel
}
EOF
run "V3 no-phi-select"