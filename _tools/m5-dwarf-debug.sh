#!/bin/bash
set -uo pipefail
D=/mnt/d/dsh_workspace/_tmp/dwarf
SNAP=/home/milo/rvv-alt/llvm-project/build-rm
OFF=/home/milo/rvv-alt/llvm-official/build-official
echo '== snapshot llc help -g =='; $SNAP/bin/llc --help 2>/dev/null | grep -E '^  -g\b|--debug' | head -5
echo '== riscv via snapshot llc =='; $SNAP/bin/llc -mtriple=riscv64 -O0 -filetype=obj $D/dwarf-test.ll -o $D/rv.o 2>&1 | tail -2; $SNAP/bin/llvm-readobj --sections $D/rv.o 2>/dev/null | grep -E 'Name: \.debug' | head -5
echo '== riscv with -g =='; $SNAP/bin/llc -mtriple=riscv64 -O0 -g -filetype=obj $D/dwarf-test.ll -o $D/rvg.o 2>&1 | tail -2; $SNAP/bin/llvm-readobj --sections $D/rvg.o 2>/dev/null | grep -E 'Name: \.debug' | head -5
echo '== rm official with -g =='; $OFF/bin/llc -mtriple=rm -O0 -g -filetype=obj $D/dwarf-test.ll -o $D/rmg.o 2>&1 | tail -3; $OFF/bin/llvm-readobj --sections $D/rmg.o 2>/dev/null | grep -E 'Name: \.debug' | head -8
