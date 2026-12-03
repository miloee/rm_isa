#!/bin/bash
ls /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/ | grep -i 'object'
grep -rn 'class MCObjectTargetWriter' /home/milo/rvv-alt/llvm-project/llvm/include/llvm/MC/ | head -3
