#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/Lanai/AsmParser
sed -n '/^bool LanaiAsmParser::parseInstruction(/,/^}/p' LanaiAsmParser.cpp | tail -40
echo '=== matchAndEmit ==='
sed -n '/^bool LanaiAsmParser::matchAndEmitInstruction(/,/^}/p' LanaiAsmParser.cpp
