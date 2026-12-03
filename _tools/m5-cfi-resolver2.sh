#!/bin/bash
S=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Object/RelocationResolver.cpp
sed -n '444,500p' "$S"
