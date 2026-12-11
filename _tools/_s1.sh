#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
cat > $D/s1.ll <<'EOF'
define float @s1(float %x) {
  %sel = select i1 false, float %x, float %x
  ret float %sel
}
EOF
run s1
# s2: select i1 phi，phi 入边是常量
cat > $D/s2.ll <<'EOF'
define float @s2(float %x, i32 %n) {
entry: br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %loop ]
  %r = phi float [ %x, %entry ], [ %r2, %loop ]
  %flag = phi i1 [ false, %entry ], [ true, %loop ]
  %sel = select i1 %flag, float %x, float %r
  %r2 = fadd float %sel, 1.000000e+00
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
run s2