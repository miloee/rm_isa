#!/bin/bash
cmake --build /home/milo/rvv-alt/llvm-official/build-official -j4 --target llc > /mnt/d/dsh_workspace/_tmp/llc-debug-build2.log 2>&1
echo rc=$?
tail -8 /mnt/d/dsh_workspace/_tmp/llc-debug-build2.log
