#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target
grep -rn 'addLiveIn(' "$S" | head -15
