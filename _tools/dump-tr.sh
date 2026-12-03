#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
sed -n '85,120p' lib/MC/TargetRegistry.cpp
echo '=== createMCObjectStreamer fallback ==='
sed -n '55,90p' lib/MC/TargetRegistry.cpp
