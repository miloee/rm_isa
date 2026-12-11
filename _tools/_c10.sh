#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
# 测试：i1 phi 的入边是 undef
cat > $D/c10.ll <<'EOF'
define float @c10(float %x, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i2, %loop ]
  %r = phi float [ %x, %entry ], [ %r2, %loop ]
  %flag = phi i1 [ undef, %entry ], [ %flag2, %loop ]
  %neg = fneg float %r
  %sel = select i1 %flag, float %neg, float %r
  %r2 = fadd float %sel, 1.000000e+00
  %flag2 = xor i1 %flag, true
  %i2 = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i2, %n
  br i1 %done, label %exit, label %loop
exit: ret float %r2
}
EOF
echo -n "c10 undef i1 phi: "; $B/llc -mtriple=rm -O1 -filetype=obj $D/c10.ll -o /dev/null >/dev/null 2>&1; echo rc=$?
$B/llc -mtriple=rm -O1 -stop-before=peephole-opt $D/c10.ll -o _tmp/c10.mir 2>/dev/null
grep -nE "COPY|PHI|noreg" _tmp/c10.mir | head -10