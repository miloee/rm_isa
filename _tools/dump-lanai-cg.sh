#!/bin/bash
d=/home/milo/rvv-alt/RM-lanai-old-20261203
ls $d
echo '=== RMTargetMachine.h ==='
cat $d/RMTargetMachine.h 2>/dev/null | head -60
echo '=== RMSubtarget.h ==='
cat $d/RMSubtarget.h 2>/dev/null | head -50
