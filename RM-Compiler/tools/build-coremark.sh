#!/bin/bash
# CoreMark -> LLVM IR（RM 编译器前端），在 WSL 里跑
set -e
CL="${RM_CLANG:-clang}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"            # RM-Compiler
OUT="$ROOT/build-coremark"
CM=/mnt/d/dsh_workspace/benchmarks/coremark
PORT=$CM/port_rm
STUBS=/mnt/d/dsh_workspace/benchmarks/stubs
ITER="${ITER:-10}"
mkdir -p "$OUT"
rm -f "$OUT"/*.ll
BASE="--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -fno-jump-tables -std=gnu89 -w -S -emit-llvm -include stddef.h"
SIZE="${SIZE:-1200}"
SEEDS="${SEEDS:--DRM_SEED1=0x8 -DRM_SEED2=0x8 -DRM_SEED3=0x8}"
DEFS="-DPERFORMANCE_RUN=1 $SEEDS -DTOTAL_DATA_SIZE=$SIZE -DITERATIONS=$ITER -DHAS_FLOAT=0 -DMAIN_HAS_NOARGC=1 -DCLOCKS_PER_SEC=1000000 -DMEM_METHOD=0 -DSEED_METHOD=SEED_VOLATILE ${EXTRA_DEFS:-}"
INC="-I$PORT -I$CM -I$CM/barebones -I$STUBS -I$ROOT/lib -include $PORT/flags.h"
for f in core_main core_list_join core_matrix core_state core_util; do
  "$CL" $BASE -O${OPT:-2} $DEFS $INC -o "$OUT/$f.ll" "$CM/$f.c"
done
"$CL" $BASE -O2 $DEFS $INC -o "$OUT/portme.ll" "$PORT/portme.c"
"$CL" $BASE -O1 -fno-inline $INC -o "$OUT/rm_libc.ll" "$ROOT/lib/rm_libc.c"
"$CL" $BASE -O2 $INC -o "$OUT/rm_printf.ll" "$ROOT/lib/rm_printf.c"
echo "IR 编译完成: $OUT/*.ll"
