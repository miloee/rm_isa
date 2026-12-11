#!/bin/bash
find /home/milo/rvv-alt -name "llvm-symbolizer*" -type f 2>/dev/null | head -5
ls /home/milo/rvv-alt/llvm-project/build/bin/ 2>/dev/null | head -20