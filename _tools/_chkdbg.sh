#!/bin/bash
cd /mnt/d/dsh_workspace
# 先清掉临时调试打印
grep -n "RM_CSEL_DEBUG\|RM_LOAD_DEBUG\|RM_NO_CSELFOLD" llvm-target/RM-mc/CodeGen/RMISelDAGToDAG.cpp llvm-target/RM-mc/CodeGen/RMTargetMachine.cpp