#!/bin/bash
# 快速回归：C 套件 O0/O2 + 编码/反汇编 + 一个基准
set -uo pipefail
cd /mnt/d/dsh_workspace
timeout 400 bash _tools/m5-c-suite.sh 2>&1 | tail -2
timeout 400 bash _tools/m5-c-suite-opt.sh 2>&1 | tail -2
timeout 300 bash _tools/m5-coremark-llc.sh 2>&1 | tail -2
