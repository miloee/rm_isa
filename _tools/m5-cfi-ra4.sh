#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/AsmPrinter
grep -n 'ReturnAddress\|DwarfRegNum\|RA' "$S/DwarfException.cpp" | head -10
grep -n 'ReturnAddress' -B3 -A3 "$S/DwarfException.cpp" | head -20
