#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm
sed -n '395,445p' $S/lib/Object/RelocationResolver.cpp
