#!/bin/bash
d=/home/milo/rvv-alt/llvm-project/build-rm/lib/Target/RM
sed -n '1,60p' $d/RMGenAsmMatcher.inc
echo '--- around 14 ---'
grep -n '#ifdef\|#ifndef\|#endif\|#define GET' $d/RMGenAsmMatcher.inc | head -12
