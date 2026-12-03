#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
grep -rn 'new DwarfDebug\|DwarfDebug(' $S/lib/CodeGen/AsmPrinter/AsmPrinter.cpp | head -5
grep -n 'doesSupportDebugInformation\|hasDebugInfo' $S/lib/CodeGen/AsmPrinter/AsmPrinter.cpp | head -10
grep -n 'DebugInfo\|Dwarf' $S/lib/CodeGen/AsmPrinter/AsmPrinter.cpp | sed -n '1,20p'
