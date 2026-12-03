#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/AsmPrinter
grep -rn 'return_address_register\|ReturnAddressRegister' "$S" | head -6
grep -rn 'ReturnAddressRegister' "$S/../../../include/llvm/CodeGen/AsmPrinter/EHStreamer.h" 2>/dev/null | head -4
