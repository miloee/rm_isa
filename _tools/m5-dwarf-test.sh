#!/bin/bash
# M5 DWARF 验收：clang(通用 IR, -g) -> llc(官方 RM) -filetype=obj -> dwarfdump
set -euo pipefail
D=/mnt/d/dsh_workspace/_tmp/dwarf
mkdir -p "$D"
CLANG=/home/milo/rvv-alt/llvm-project/build/bin/clang
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
"$CLANG" -O0 -g -S -emit-llvm /mnt/d/dsh_workspace/RM-Compiler/tests/dwarf-test.c -o "$D/dwarf-test.ll"
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/dwarf-test.ll" -o "$D/dwarf-test.o"
echo '--- sections ---'
"$BIN/llvm-readobj" --sections "$D/dwarf-test.o" | grep -E 'Name: \.debug' || true
echo '--- dwarfdump --debug-info ---'
"$BIN/llvm-dwarfdump" --debug-info "$D/dwarf-test.o" | head -30
echo '--- dwarfdump --debug-line ---'
"$BIN/llvm-dwarfdump" --debug-line "$D/dwarf-test.o" | head -20
