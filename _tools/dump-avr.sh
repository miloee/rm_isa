#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm/lib/Target/AVR
grep -n 'class .*AsmOperand\|Operand<' AVRInstrInfo.td | head -20
echo '=== AsmOperandClass defs ==='
grep -n 'AsmOperandClass' -A3 AVRInstrInfo.td | head -40
echo '=== parser isImm/parseOperand ==='
grep -n 'isImm()\|parseOperand(OperandVector\|createImmOperand\|createToken' AVRAsmParser.cpp | head -15
