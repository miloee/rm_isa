#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/include/llvm/Target/Target.td
grep -n 'class Register' -A 20 "$S" | head -25
