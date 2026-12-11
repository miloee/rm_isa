#!/bin/bash
cd /mnt/d/dsh_workspace
sed -n '30,60p' llvm-target/RM-mc/RMInstrInfo.td
echo "=== 模拟器 LDP/STP 语义:"
grep -n "ldp\|stp" RM-Tools/sim/sim.cpp | head -20