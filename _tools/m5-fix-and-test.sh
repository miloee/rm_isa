#!/bin/bash
set -uo pipefail
F=/home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Object/RelocationResolver.cpp
sed -i 's/  return UnknownAddressType;/  llvm_unreachable("Invalid relocation type");/' "$F"
cd /home/milo/rvv-alt/llvm-official/build-official
make -j16 llvm-dwarfdump llvm-readobj llvm-objdump 2>&1 | tail -2
bash /mnt/d/dsh_workspace/_tools/m5-dwarf-test.sh 2>&1 | tail -45
