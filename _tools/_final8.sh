#!/bin/bash
cd /mnt/d/dsh_workspace
echo "########## acceptance（MUL_LOHI 改动后）"
bash _tools/accept-all.sh --full 2>&1 | tail -2
echo "########## 三路静态（主基准）"
python3 _tools/cmp-embedded.py 2>&1 | tail -7