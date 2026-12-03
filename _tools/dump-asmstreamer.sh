#!/bin/bash
cd /home/milo/rvv-alt/llvm-project
echo '=== RegisterAsmStreamer decl ==='
grep -n 'RegisterAsmStreamer' -A6 llvm/include/llvm/MC/TargetRegistry.h
echo '=== createAsmStreamer helpers ==='
grep -rn 'createAsmStreamer' llvm/include/llvm/MC/MCStreamer.h llvm/lib/MC/MCStreamer.cpp | head -10
echo '=== example targets ==='
grep -rn 'RegisterAsmStreamer' llvm/lib/Target/MSP430 llvm/lib/Target/Lanai llvm/lib/Target/Hexagon 2>/dev/null | head -10
