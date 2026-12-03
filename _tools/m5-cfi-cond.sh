#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/AsmPrinter/AsmPrinter.cpp
grep -n 'emitCFIStartProc' -B10 -A5 "$S" | head -40
grep -n 'getFrameInstructions' -B5 -A10 "$S" | head -30
