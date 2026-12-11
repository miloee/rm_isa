#!/bin/bash
ls /home/milo/rvv-alt/llvm-project/build/bin/ | grep -i symbol
find / -maxdepth 6 -name "llvm-symbolizer" -type f 2>/dev/null | head -3