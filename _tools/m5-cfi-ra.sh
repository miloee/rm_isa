#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/AsmPrinter
grep -rn 'ReturnAddressRegister\|return_address\|getRARegister' "$S"/DwarfCFIException.cpp "$S"/EHStreamer.cpp "$S"/DwarfException.cpp 2>/dev/null | head -10
grep -rn 'getRARegister' /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/CodeGen/TargetRegisterInfo.h | head -3
