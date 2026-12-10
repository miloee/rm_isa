#!/bin/bash
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
# generate one replaced IR
python3 - <<PY
import re
src="/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll"
ls=open(src,encoding="utf-8").read().split(chr(10))
i=next(i for i,l in enumerate(ls) if "= select i1" in l)
m=re.match(r"\s*(%\w+) = select i1 %\w+, (\w+) ([^,]+), (\w+) ([^\n]+)", ls[i])
res,t1,v1,t2,v2=m.groups()
ls[i]="  "+res+" = "+t2+" "+v2.strip()
open("/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-sel0.ll","w",encoding="utf-8").write(chr(10).join(ls))
print("line",i+1,"replaced")
PY
echo ===RV-compile===
$BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -O2 -filetype=obj /mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-sel0.ll -o /tmp/lms-sel0-rv.o 2>&1 | head -5
echo rc=$?
