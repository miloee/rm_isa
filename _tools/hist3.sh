#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=/mnt/d/dsh_workspace/_tmp/hist
mkdir -p "$D"
for f in core_main core_list_join core_matrix core_state core_util portme; do
  "$BIN/llc" -mtriple=rm -O2 "/mnt/d/dsh_workspace/RM-Compiler/build-coremark/$f.ll" -o "$D/$f.s"
done
cat "$D"/*.s > "$D/all.s"
echo total=$(grep -cE '^\s+[a-z]' "$D/all.s")
echo "lu12i_zero=$(grep -cE '^\s+lu12i [a-z0-9]+, 0$' "$D/all.s")  lu12i_all=$(grep -cE '^\s+lu12i ' "$D/all.s")"
echo "addi_zero=$(grep -cE '^\s+addi [a-z0-9]+, [a-z0-9]+, 0$' "$D/all.s")"
echo "slli32=$(grep -cE '^\s+slli [a-z0-9]+, [a-z0-9]+, 32$' "$D/all.s")  srli32=$(grep -cE '^\s+srli [a-z0-9]+, [a-z0-9]+, 32$' "$D/all.s")  srai32=$(grep -cE '^\s+srai [a-z0-9]+, [a-z0-9]+, 32$' "$D/all.s")"
echo '--- top'; grep -oE '^\s+[a-z0-9.]+' "$D/all.s" | tr -d '\t ' | sort | uniq -c | sort -rn | head -18
