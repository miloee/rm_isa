#!/bin/bash
cd /mnt/d/dsh_workspace
grep -n "0x69\|SWX\|STX\|store_indexed\|indexed" RM-Tools/sim/sim.cpp | head -20
echo "=== 找 load/store 解码处:"
grep -n "LWX\|LBX\|lwx" RM-Tools/sim/sim.cpp | head -10