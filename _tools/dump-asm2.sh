#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
echo '=== AsmStreamerCtorTy ==='
grep -n 'AsmStreamerCtorTy' -B3 -A6 include/llvm/MC/TargetRegistry.h | head -30
echo '=== createAsmStreamer definition ==='
grep -rn 'createAsmStreamer' lib/MC/*.cpp include/llvm/MC/*.h | head -10
echo '=== who calls RegisterAsmStreamer ==='
grep -rn 'RegisterAsmStreamer(' lib/Target/*/MCTargetDesc/*.cpp | head -8
