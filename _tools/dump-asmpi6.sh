#!/bin/bash
f=/home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/MCParser/MCTargetAsmParser.h
grep -n 'class MCTargetAsmParser\|virtual \|bool ParseDirective\|onEndOfFile' $f | sed -n '1,60p'
