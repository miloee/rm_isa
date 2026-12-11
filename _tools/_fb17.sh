#!/bin/bash
cd /mnt/d/dsh_workspace
sed -n '425,470p' RM-Tools/sim/sim.cpp
echo "=== 执行处 idx:"
grep -n "case 0x64\|case 0x65\|case 0x66\|case 0x67\|case 0x68\|case 0x69\|case 0x6A" RM-Tools/sim/sim.cpp | head