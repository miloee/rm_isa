#!/bin/bash
D=/mnt/d/dsh_workspace/_tmp/malardalen-llc
echo ===O2-only-opcodes===
for op in select fpext fptrunc fcmp fdiv fmul fadd fneg call; do
  a=$(grep -c " $op " $D/lms-lms.ll 2>/dev/null || echo 0)
  b=$(grep -c " $op " $D/lms--O0.ll 2>/dev/null || echo 0)
  echo "$op O2=$a O0=$b"
done
echo ===O0 IR has select?===
grep -c select $D/lms--O0.ll 2>/dev/null || echo none
