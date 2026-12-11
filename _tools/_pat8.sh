#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
cat > $D/pI.ll <<'EOF'
define i32 @pI(i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %flag = phi i1 [ true, %entry ], [ %flag2, %cont ]
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %cont
cont: br label %loop
exit: ret i32 0
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pI.ll -o /dev/null >/dev/null 2>&1; echo "pI(i1 phi only) $o rc=$?"; done
cat > $D/pJ.ll <<'EOF'
define i32 @pJ(i1 %c) {
entry:
  %x = zext i1 %c to i64
  ret i32 0
}
EOF
for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj $D/pJ.ll -o /dev/null >/dev/null 2>&1; echo "pJ(zext i1) $o rc=$?"; done