#!/bin/bash
grep -n "findNextSource" -A 40 /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/CodeGen/PeepholeOptimizer.cpp | sed -n '1,70p'