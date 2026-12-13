#!/bin/bash
# M5 C 级端到端：clang(通用 IR) -> 官方 llc RM 目标文件 -> ld.lld -> spike-rm 执行 main
set -euo pipefail
D=/mnt/d/dsh_workspace/_tmp/dwarf
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
SPIKE=/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike
mkdir -p "$D"
printf '.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n' > "$D/start-c.s"
"$BIN/llvm-mc" -triple=rm -filetype=obj "$D/start-c.s" -o "$D/start-c.o"
"$BIN/llc" -mtriple=rm -O0 -filetype=obj "$D/dwarf-test.ll" -o "$D/dwarf-test.o"
"$BIN/ld.lld" -m elf64rm -e _start -o "$D/dwarf-test.elf" "$D/start-c.o" "$D/dwarf-test.o"
echo '== run on spike-rm =='
"$SPIKE" "$D/dwarf-test.elf" --dump-regs --out-addr 0x121c4 2>&1 | tail -3
