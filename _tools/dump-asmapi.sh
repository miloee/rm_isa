#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCParser/MCTargetAsmParser.h
grep -n 'MatchRegisterName\|getLoc()\|Error(' $f | head -12
echo '=== MCAsmParserExtension / MCTargetAsmParser base ==='
grep -n 'class MCTargetAsmParser' $f
