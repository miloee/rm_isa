#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/csuite-opt
for n in t1_arith t7_fp; do
  echo "== $n llc log (head)"; head -6 "$D/$n.llc.log" 2>/dev/null
  echo "== $n llc log (grep)"; grep -m3 -oE 'cannot select[^\n]*' "$D/$n.llc.log" 2>/dev/null
done
