#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM
echo '=== printer generated around 1810-1830 ==='
sed -n '1810,1832p' $d/RMGenAsmWriter.inc
echo '=== instrinfo head ==='
head -30 $d/RMGenInstrInfo.inc
echo '=== instrinfo around 1470 ==='
sed -n '1465,1485p' $d/RMGenInstrInfo.inc
