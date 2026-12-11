#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
$B/llc -mtriple=rm -O1 -verify-machineinstrs -filetype=obj $D/c5.ll -o /dev/null 2>&1 | head -8
echo "---"
# 让 i1 非法：尝试 select i1 的 cond 先 zext 到 i32 再由 lowering 处理
cat > $D/c9.ll <<'EOF'
@g = internal global i1 false, align 4
define float @c9(i32 %n) {
entry:
  %gv = load i1, ptr @g, align 4
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %cont ]
  %r = phi float [ 1.000000e+00, %entry ], [ %r2, %cont ]
  %flag = phi i1 [ %gv, %entry ], [ %flag2, %cont ]
  %fi = zext i1 %flag to i32
  %cond = icmp ne i32 %fi, 0
  %neg = fneg float %r
  %sel = select i1 %cond, float %neg, float %r
  %r2 = phi float [ %sel, %cont ]
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
echo -n "c9 (zext i1->i32 as cond): "; $B/llc -mtriple=rm -O1 -filetype=obj $D/c9.ll -o /dev/null >/dev/null 2>&1; echo rc=$?