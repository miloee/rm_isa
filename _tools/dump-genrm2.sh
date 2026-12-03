#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM/RMGenInstrInfo.inc
grep -n '#ifdef GET_INSTRINFO' $f
echo '--- MC_DESC start ---'
n=$(grep -n '#ifdef GET_INSTRINFO_MC_DESC' $f | cut -d: -f1)
sed -n "${n},$((n+25))p" $f
