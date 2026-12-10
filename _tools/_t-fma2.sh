#!/bin/bash
cd /mnt/d/dsh_workspace
sed -n '244,252p' /tmp/lp2.s
echo "=== static compare ==="
python3 _tools/rm-vs-rv-static.py 2>&1 | tail -13
