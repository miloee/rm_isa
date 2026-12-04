#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
timeout 400 bash _tools/m5-c-suite-opt.sh 2>&1 | tail -4
timeout 400 bash _tools/m5-c-suite.sh 2>&1 | tail -2
