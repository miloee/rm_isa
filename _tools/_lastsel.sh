#!/bin/bash
cd /mnt/d/dsh_workspace
# 从 km 的 trace 里找最后一个成功 SELECT 的节点类型
grep "SELECT" _tmp/km.trace | tail -3
echo "=== 崩溃前最后一个 SELECT 行号:"
grep -n "SELECT" _tmp/km.trace | tail -1