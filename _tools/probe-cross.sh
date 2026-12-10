#!/bin/bash
for x in aarch64-linux-gnu-gcc aarch64-linux-gnu-ld qemu-aarch64 qemu-aarch64-static clang arm-linux-gnueabihf-gcc riscv64-linux-gnu-gcc spike; do
  printf "%-26s " "$x"
  command -v "$x" || echo MISSING
done
echo ---
ls /home/milo/rvv-alt/llvm-official/build-official/bin/ | head -30
