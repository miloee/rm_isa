#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/tacle-llc
# 检查 0x11eb8 处的 swx 编码：rd/rs1/rs2 字段
$B/llvm-mc -triple=rm --disassemble 2>/dev/null <<< "0x0c401a40" | head -3
echo "---"
# 用 rmsim 的 trace 解出的汇编: swx r3, r4, r0  => 值 r3, 基址 r4, 索引 r0?
grep -n "SWX" -A 20 RM-Tools/sim/sim.cpp | head -40