#!/bin/bash
cd /mnt/d/dsh_workspace
bash _tools/accept-all.sh --full > _tmp/accept.log 2>&1
echo "rc=$?"
tail -22 _tmp/accept.log