#!/bin/bash
cd /mnt/d/dsh_workspace
rm -rf _tmp/cmp-bench
cp -r _tmp/cmpbench _tmp/cmp-bench 2>/dev/null
ls _tmp/cmp-bench/*.elf | head -8
bash _tools/cmp-dyn-stats.sh 2>&1 | tail -12