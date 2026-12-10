#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
echo "coremark.rv.elf FP instrs: "$($B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/coremark.rv.elf 2>/dev/null | grep -cE "\t(fadd|fmul|fld|fsd|fcvt|fmadd)")
echo "dhrystone.rv.elf FP instrs: "$($B/llvm-objdump -d --no-show-raw-insn _tmp/cmpbench/dhrystone.rv.elf 2>/dev/null | grep -cE "\t(fadd|fmul|fld|fsd|fcvt|fmadd)")
echo "linpack.rv.elf FP instrs: "$($B/llvm-objdump -d --no-show-raw-insn _tmp/lp-dyn3/linpack.rv.elf 2>/dev/null | grep -cE "\t(fadd|fmul|fld|fsd|fcvt|fmadd)")
