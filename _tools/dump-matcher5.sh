#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM
echo '=== matcher MCK_Imm area ==='
sed -n '585,600p' $d/RMGenAsmMatcher.inc
sed -n '650,670p' $d/RMGenAsmMatcher.inc
echo '=== line 1425-1435 ==='
sed -n '1420,1440p' $d/RMGenAsmMatcher.inc
