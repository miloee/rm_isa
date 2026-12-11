#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/sqrtmin
run(){ for o in O0 O1 O2; do $B/llc -mtriple=rm -$o -filetype=obj "$D/$1.ll" -o /dev/null >/dev/null 2>&1; echo -n "$1 $o=$? "; done; echo; }
cat > $D/n1.ll <<'EOF'
define i1 @n1() { ret i1 false }
EOF
run n1
cat > $D/n2.ll <<'EOF'
@g = internal global i1 false
define i1 @n2() { %v = load i1, ptr @g; ret i1 %v }
EOF
run n2
echo "--- n2 MIR:"
$B/llc -mtriple=rm -O1 -stop-before=peephole-opt $D/n2.ll -o _tmp/n2.mir 2>/dev/null
sed -n '/body:/,$p' _tmp/n2.mir | head -12