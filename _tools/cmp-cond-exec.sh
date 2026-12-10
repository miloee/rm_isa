#!/bin/bash
# 条件执行对比：同一 IR 经同一 LLVM llc -O2 生成 RM / RV64GC 对象，
# 统计动态对应的静态指令形态：RM 用 csel（无分支），RV 用条件分支。
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/cond-exec
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p "$D"

cat > "$D/cases.ll" <<EOF
define i64 @max(i64 %a, i64 %b) {
entry:
  %c = icmp sgt i64 %a, %b
  %r = select i1 %c, i64 %a, i64 %b
  ret i64 %r
}

define i64 @absdiff(i64 %a, i64 %b) {
entry:
  %d = sub i64 %a, %b
  %c = icmp sgt i64 %d, 0
  %r = select i1 %c, i64 %d, i64 0
  ret i64 %r
}

define i64 @clamp(i64 %x, i64 %lo, i64 %hi) {
entry:
  %c1 = icmp slt i64 %x, %lo
  %t = select i1 %c1, i64 %lo, i64 %x
  %c2 = icmp sgt i64 %t, %hi
  %r = select i1 %c2, i64 %hi, i64 %t
  ret i64 %r
}
EOF

$BIN/llc -mtriple=rm -O2 -filetype=obj "$D/cases.ll" -o "$D/cases.rm.o"
$BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -O2 -filetype=obj "$D/cases.ll" -o "$D/cases.rv.o"

rmdis=$($BIN/llvm-objdump -d "$D/cases.rm.o" 2>/dev/null)
rvdis=$($BIN/llvm-objdump -d "$D/cases.rv.o" 2>/dev/null)
echo "=== RM (conditional-select ISA) ==="
echo "$rmdis" | grep -E "^[0-9a-f]+:" | sed "s/^ *//"
echo "  => instructions=$(echo "$rmdis" | grep -cE "^[[:space:]]*[0-9a-f]+:"), csel=$(echo "$rmdis" | grep -c csel), condbr=$(echo "$rmdis" | grep -cE "\bb(ne|eq|lt|ge|gt|le)\b")"
echo "=== RV64GC (branch-based) ==="
echo "$rvdis" | grep -E "^[0-9a-f]+:" | sed "s/^ *//"
echo "  => instructions=$(echo "$rvdis" | grep -cE "^[[:space:]]*[0-9a-f]+:"), condbr=$(echo "$rvdis" | grep -cE "\b(bne|beq|blt|bge|bltu|bgeu)\b")"
