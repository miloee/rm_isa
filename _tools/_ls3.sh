#!/bin/bash
cd /mnt/d/dsh_workspace
ls _tools/*.sh | grep -vE "_tools/_" | tail -40
echo "=== embedded suite runners:"
grep -l "RESULT:" _tools/m5-*.sh 2>/dev/null | head -30