#!/bin/bash
python3 /mnt/d/dsh_workspace/_tools/debug-node-name.py /home/milo/rvv-alt/llvm-official/llvm-project-23.1.7.src/llvm/lib/Target/RM/CodeGen/RMISelDAGToDAG.cpp
python3 /mnt/d/dsh_workspace/_tools/debug-node-name.py /mnt/d/dsh_workspace/llvm-target/RM-mc/CodeGen/RMISelDAGToDAG.cpp
cmake --build /home/milo/rvv-alt/llvm-official/build-official -j4 --target llc > /mnt/d/dsh_workspace/_tmp/llc-debug-build3.log 2>&1
echo build_rc=$?
tail -3 /mnt/d/dsh_workspace/_tmp/llc-debug-build3.log
