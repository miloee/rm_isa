#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
grep -n 'virtual' include/llvm/MC/MCTargetAsmParser.h | head -30
echo '=== MCParsedAsmOperand virtuals ==='
grep -n 'virtual' include/llvm/MC/MCParser/MCParsedAsmOperand.h
echo '=== MatchResult ==='
grep -n 'enum MatchResult' -A5 include/llvm/MC/MCParser/MCTargetAsmParser.h
