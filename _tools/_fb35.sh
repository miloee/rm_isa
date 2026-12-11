#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p _tmp/fbmin
cat > _tmp/fbmin/t.ll <<'EOF'
define i32 @kmain(i32 %n) {
entry:
  %a = alloca [1024 x float], align 4
  %b = alloca [1024 x float], align 4
  %p = getelementptr [1024 x float], ptr %a, i64 0, i64 0
  store float 1.0, ptr %p
  %q = getelementptr [1024 x float], ptr %b, i64 0, i64 0
  store float 2.0, ptr %q
  ret i32 3
}
EOF
echo "=== asm:"; $B/llc -mtriple=rm -O2 _tmp/fbmin/t.ll -o - 2>/dev/null | grep -E "r18|r63"
echo "=== obj:"; $B/llc -mtriple=rm -O2 -filetype=obj _tmp/fbmin/t.ll -o _tmp/fbmin/t.o 2>/dev/null && $B/llvm-objdump -d --triple=rm _tmp/fbmin/t.o 2>/dev/null | grep -E "r18|r63"