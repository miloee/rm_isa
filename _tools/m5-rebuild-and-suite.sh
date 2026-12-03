#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace && bash llvm-target/RM-mc/build-rm-lld.sh /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src /home/milo/rvv-alt/llvm-official/build-official 2>&1 | grep -E 'error:|done' | head -6
bash /mnt/d/dsh_workspace/_tools/m5-c-suite-debug.sh 2>&1 | head -80
