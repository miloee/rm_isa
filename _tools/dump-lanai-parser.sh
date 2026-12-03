#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/lib/Target/Lanai/AsmParser/LanaiAsmParser.cpp
grep -n 'class LanaiAsmParser\|bool is\|parseOperand\|ParseInstruction\|MatchAndEmitInstruction\|parseRegister\|parseImmediate\|addImmOperands\|addRegOperands\|createToken\|createReg\|createImm\|MatchInstructionImpl' $f | head -50
echo '=== class body ==='
sed -n '/class LanaiAsmParser : public MCTargetAsmParser/,/^};/p' $f | head -80
