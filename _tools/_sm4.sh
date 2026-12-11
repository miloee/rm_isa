#!/bin/bash
cd /mnt/d/dsh_workspace
sed -i "s|^BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -S -emit-llvm'|BASE='--target=riscv64-unknown-elf -march=rv64imafd -mabi=lp64d -fno-builtin -ffreestanding -std=gnu89 -w -ffp-contract=off -S -emit-llvm'|" _tools/m5-scimark2-llc.sh
grep -n "^BASE=" _tools/m5-scimark2-llc.sh
bash _tools/m5-scimark2-llc.sh 2>&1 | tail -14