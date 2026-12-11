#!/bin/bash
cd /mnt/d/dsh_workspace
ls _tmp/cmp-bench/*.rm.elf 2>/dev/null | head -5
echo "=== 需要重建 cmp-bench（旧 ELF 是改 pass 前的）:"
bash _tools/build-cmp-bench.sh 2>&1 | tail -8