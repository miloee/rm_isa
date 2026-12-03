#!/bin/bash
ls -d /home/milo/rvv-alt/RM-* 2>/dev/null
for d in /home/milo/rvv-alt/RM-*; do echo "=== $d ==="; ls $d | head -20; done
