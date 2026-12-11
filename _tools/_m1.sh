#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
# 最小：load i1 -> select
cat > $D/m1.ll <<'EOF'
@g = internal global i1 false, align 4
define float @m1(float %x) {
  %v = load i1, ptr @g, align 4
  %neg = fneg float %x
  %sel = select i1 %v, float %neg, float %x
  ret float %sel
}
EOF
run m1
# m2: load i1 -> zext -> select
cat > $D/m2.ll <<'EOF'
@g = internal global i1 false, align 4
define float @m2(float %x) {
  %v = load i1, ptr @g, align 4
  %z = zext i1 %v to i64
  %c = icmp ne i64 %z, 0
  %neg = fneg float %x
  %sel = select i1 %c, float %neg, float %x
  ret float %sel
}
EOF
run m2
echo "--- m1 MIR:"
$B/llc -mtriple=rm -O1 -stop-before=peephole-opt $D/m1.ll -o _tmp/m1.mir 2>/dev/null
sed -n '/body:/,$p' _tmp/m1.mir | head -20