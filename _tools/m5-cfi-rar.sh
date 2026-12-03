#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'RAReg' "$S/include/llvm/MC/MCDwarf.h" "$S/lib/MC/MCDwarf.cpp" | head -8
grep -rn 'RAReg\|RARegister' "$S/lib/CodeGen/AsmPrinter/DwarfCFIException.cpp" "$S/lib/CodeGen/AsmPrinter/EHStreamer.cpp" | head -6
