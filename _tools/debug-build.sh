#!/bin/bash
cmake --build /home/milo/rvv-alt/llvm-official/build-official -j4 --target llc > /mnt/d/dsh_workspace/_tmp/llc-debug-build.log 2>&1
echo rc=$?
grep -n -B3 -A3 "error:" /mnt/d/dsh_workspace/_tmp/llc-debug-build.log | head -30
