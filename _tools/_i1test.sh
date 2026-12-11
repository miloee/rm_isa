#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
cat > $D/i1a.ll <<'EOF'
define i32 @i1a() {
  %x = zext i1 true to i32
  ret i32 %x
}
EOF
run i1a
cat > $D/i1b.ll <<'EOF'
@g = internal global i1 false, align 4
define i32 @i1b() {
  %v = load i1, ptr @g, align 4
  %z = zext i1 %v to i32
  ret i32 %z
}
EOF
run i1b
cat > $D/i1c.ll <<'EOF'
@g = internal global i1 false, align 4
define i1 @i1c() {
  %v = load i1, ptr @g, align 4
  ret i1 %v
}
EOF
run i1c
# 看 i1c 的 MIR
$B/llc -mtriple=rm -O1 -stop-before=peephole-opt $D/i1c.ll -o _tmp/i1c.mir 2>/dev/null
grep -nE "COPY|PHI|r63|ADDI" _tmp/i1c.mir | head -8