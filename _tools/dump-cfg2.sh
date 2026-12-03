#!/bin/bash
cd /home/milo/rvv-alt/llvm-project/llvm
sed -n '120,175p' cmake/modules/LLVM-Config.cmake
echo '=== add_llvm_component_group ==='
grep -n 'function(add_llvm_component_group\|macro(add_llvm_component_group' -A25 cmake/modules/AddLLVM.cmake | head -40
