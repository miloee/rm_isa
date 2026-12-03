#!/bin/bash
# M5 DWARF 验收：clang 通用 IR(-g) -> 官方 llc RM -> .o(含 .debug_*，R_RM_32 可解析) -> dwarfdump 校验
set -uo pipefail
D=/mnt/d/dsh_workspace/_tmp/dwarf
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
mkdir -p "$D"
"$CLANG" -O0 -g -S -emit-llvm /mnt/d/dsh_workspace/RM-Compiler/tests/dwarf-test.c -o "$D/dwarf-test.ll"
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/dwarf-test.ll" -o "$D/dwarf-test.o"
echo "== sections =="
"$BIN/llvm-readobj" --sections "$D/dwarf-test.o" | grep -E 'Name: \.debug' | sed 's/^ *//' | head -10
echo "== dwarfdump --verify =="
"$BIN/llvm-dwarfdump" --verify "$D/dwarf-test.o" 2>&1 | tail -8
echo "== DWARF version =="
"$BIN/llvm-dwarfdump" --debug-info "$D/dwarf-test.o" | grep -m2 -E 'version|unit_type'
echo "== subprograms =="
"$BIN/llvm-dwarfdump" --debug-info "$D/dwarf-test.o" | grep -E 'DW_TAG_subprogram|DW_AT_name|DW_AT_frame_base|DW_AT_low_pc' | head -18
echo "== line table rows (pc -> line) =="
"$BIN/llvm-dwarfdump" --debug-line "$D/dwarf-test.o" | grep -A6 'Address' | head -14
