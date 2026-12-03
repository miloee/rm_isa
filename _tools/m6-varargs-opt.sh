#!/bin/bash
# M6 第四轮：栈参数（10+ 参数调用）+ 变参函数（printf 风格）
#
# 验收标准：rmsim 与 spike-rm 上输出逐字节一致、退出码一致，且等于期望文本。
# 覆盖：
#   - sum11: 8 个寄存器参数 + 3 个栈参数（callee/caller 两侧）
#   - mix10 / ptr_arg: 提升后的 i32 槽、指针宽度栈参数
#   - vsum3 / vsum8 / vsum9: va_list 游标在"寄存器保存区 -> 调用者栈参数"
#     边界上的三种情况（Idx=3, Idx=8 且无命名栈参、Idx=8 且有命名栈参）
#   - rm_printf: %d %x %s %c %ld %lx %lu %% ，含 11 个可变参数（溢出到栈）
set -uo pipefail
ROOT=/mnt/d/dsh_workspace
D=$ROOT/_tmp/m6varargs-opt
SRC=$ROOT/RM-Compiler/tests/m6
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
RMSIM=$ROOT/RM-Tools/sim/rmsim
mkdir -p "$D"

for f in libc varargs; do
  "$CLANG" -O2 -fno-builtin -S -emit-llvm "$SRC/$f.c" -o "$D/$f.ll" || exit 1
  timeout 120 "$BIN/llc" -mtriple=rm -O2 -filetype=obj "$D/$f.ll" -o "$D/$f.o" || exit 1
done
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/syscalls2.s" -o "$D/syscalls.o" || exit 1
"$BIN/llvm-mc" -triple=rm -filetype=obj "$SRC/crt0.s" -o "$D/crt0.o" || exit 1
"$BIN/ld.lld" -m elf64rm -T "$ROOT/_tools/m6/rm-flat.ld" -o "$D/varargs.elf" \
  "$D/crt0.o" "$D/syscalls.o" "$D/libc.o" "$D/varargs.o" || exit 1
"$BIN/llvm-objcopy" -O binary "$D/varargs.elf" "$D/varargs.bin" || exit 1

cat > "$D/expected.txt" <<'EOF'
M6 varargs: begin
sum11 = 506
mix10 = -5
ptr_arg = 304
vsum3 = 1222
vsum8 = 128
vsum9 = 340
mix_vararg = 1157
dmix = 3ff8000000000064
fmt: -42 beef RM Z
long: -1234567890123 deadbeefcafe 18446744073709551615
regs->stack: 11 22 33 44 55 66 77 88 99 110 121
mix: 1 two 3 4 5 six 7 8 9 a 11
percent: 100% done
M6 varargs: end
EOF

o1=$(timeout 120 "$RMSIM" --image "$D/varargs.bin" --entry 0 --syscall --max-steps 1000000 2>&1); r1=$?
o2=$(timeout 120 "$SPIKE" --image "$D/varargs.bin" --entry 0 --syscall --max-steps 1000000 2>&1); r2=$?
echo '== rmsim =='; printf '%s\n' "$o1"; echo "rc=$r1"
echo '== spike-rm =='; printf '%s\n' "$o2"; echo "rc=$r2"

fail=0
if [ "$o1" != "$o2" ]; then echo 'DIFF: rmsim 与 spike-rm 输出不一致'; fail=1; fi
if [ "$r1" != "$r2" ]; then echo 'DIFF: rmsim 与 spike-rm 退出码不一致'; fail=1; fi
if [ "$r1" != "0" ]; then echo "FAIL: 退出码 $r1 != 0"; fail=1; fi
if ! printf '%s\n' "$o1" | diff -u "$D/expected.txt" - ; then
  echo 'FAIL: 输出与期望文本不符'; fail=1
fi
if [ "$fail" = 0 ]; then
  echo 'RESULT: PASS (varargs + stack args：rmsim == spike-rm == expected, exit 0)'
else
  echo 'RESULT: FAIL'; exit 1
fi