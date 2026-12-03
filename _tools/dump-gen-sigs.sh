#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM
echo '=== InstrInfo ctor ==='
grep -n 'RMGenInstrInfo(' $d/RMGenInstrInfo.inc | head -3
grep -n 'GET_INSTRINFO_CTOR_DTOR' -A15 $d/RMGenInstrInfo.inc | head -20
echo '=== SubtargetInfo class ==='
grep -n 'class RMGenSubtargetInfo' -A12 $d/RMGenSubtargetInfo.inc | head -20
echo '=== RegisterInfo ctor ==='
grep -n 'class RMGenRegisterInfo' -A10 $d/RMGenRegisterInfo.inc | head -15
