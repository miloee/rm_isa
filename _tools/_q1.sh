#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
cat > $D/q1.ll <<'EOF'
define i32 @q1(ptr %p) {
  %v = load i1, ptr %p, align 4
  %z = zext i1 %v to i32
  ret i32 %z
}
EOF
for o in O0 O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj $D/q1.ll -o /dev/null >/dev/null 2>&1
  echo "q1(ptr) $o rc=$?"
done
cat > $D/q2.ll <<'EOF'
@g = internal global i1 false, align 4
define i32 @q2() {
  %v = load i1, ptr @g, align 4
  %z = zext i1 %v to i32
  ret i32 %z
}
EOF
for o in O0 O1 O2; do
  $B/llc -mtriple=rm -$o -filetype=obj $D/q2.ll -o /dev/null >/dev/null 2>&1
  echo "q2(global) $o rc=$?"
done
echo "--- q1 MIR:"
$B/llc -mtriple=rm -O1 -stop-before=peephole-opt $D/q1.ll -o _tmp/q1.mir 2>/dev/null
sed -n '/body:/,$p' _tmp/q1.mir | head -12