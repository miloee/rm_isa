#!/bin/bash
cd /mnt/d/dsh_workspace
grep -n "lms_return" -A 25 benchmarks/taclebench/upstream/bench/kernel/lms/lms.c | head -35