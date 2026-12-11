#!/bin/bash
cd /mnt/d/dsh_workspace
# linpack 单独跑（时间校准脚本）
bash _tools/linpack-dyn-fixed.sh 2>&1 | tail -8