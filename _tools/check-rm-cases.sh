#!/bin/bash
cd /home/milo/rvv-alt/llvm-project
grep -n 'Triple::rm\|case rm' llvm/lib/TargetParser/Triple.cpp
