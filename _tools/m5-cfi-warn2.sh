#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/DebugInfo/DWARF/DWARFContext.cpp
sed -n '2295,2335p' "$S"
