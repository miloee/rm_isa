#!/bin/bash
which riscv64-unknown-elf-ld riscv64-linux-gnu-ld 2>/dev/null
ls /home/milo/rvv-alt/llvm-project/build/bin/ | grep -i "ld\|lld" | head -5
ls /home/milo/rvv-alt/llvm-official/build-official/bin/ | grep -i "lld" | head -5