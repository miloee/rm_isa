#!/bin/bash
n=$(grep -n 'CFI_INSTRUCTION' /tmp/all.mir | head -1 | cut -d: -f1)
sed -n "$((n-60)),$((n+2))p" /tmp/all.mir | grep -nE 'After|Before|Machine code|Function|analyze|pass' | tail -12
echo '--- header around'; sed -n "$((n-60)),$((n-3))p" /tmp/all.mir | tail -20
