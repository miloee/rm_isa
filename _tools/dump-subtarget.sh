#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM
grep -n 'GenSubtargetInfo' $d/RMGenSubtargetInfo.inc | head -5
sed -n '1,60p' $d/RMGenSubtargetInfo.inc
