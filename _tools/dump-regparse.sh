#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
grep -n 'MatchRegisterName\|MatchRegisterAltName' include/llvm/MC/MCParser/MCTargetAsmParser.h include/llvm/MC/MCParser/MCAsmParser.h | head
echo '=== LanaiAsmParser::parseRegister ==='
sed -n '/^LanaiAsmParser::parseRegister(bool/,/^}/p' lib/Target/Lanai/AsmParser/LanaiAsmParser.cpp
sed -n '/^bool LanaiAsmParser::parseRegister(MCRegister/,/^}/p' lib/Target/Lanai/AsmParser/LanaiAsmParser.cpp
