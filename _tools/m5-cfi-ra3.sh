#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rln 'DwarfCFIException' "$S/lib" | head -5
grep -rn 'DwarfRegNum' "$S/lib/CodeGen/AsmPrinter/DwarfCFIException.cpp" 2>/dev/null | head -5
grep -rn 'DwarfRegNum\|ReturnAddress' "$S/include/llvm/CodeGen/AsmPrinter/EHStreamer.h" 2>/dev/null | head -5
