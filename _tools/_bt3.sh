#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
setarch $(uname -m) -R $B/llc -mtriple=rm -O1 -filetype=obj _tmp/sqrtmin/c5.ll -o /dev/null 2>&1 | grep -oE "^[0-9]+ +llc +0x[0-9a-f]+" | head -8 > _tmp/bt3.txt
cat _tmp/bt3.txt
python3 - <<'PY'
import bisect
rows=[]
for ln in open('/mnt/d/dsh_workspace/_tmp/llc.nm'):
    p=ln.split(' ',2)
    if len(p)<3: continue
    try: a=int(p[0],16)
    except: continue
    rows.append((a,p[2].strip()))
rows.sort()
base=0x555555554000
for ln in open('/mnt/d/dsh_workspace/_tmp/bt3.txt'):
    p=ln.split()
    addr=int(p[2],16)
    off=addr-base
    i=bisect.bisect_right(rows,(off,'\xff'))-1
    if i>=0:
        a,n=rows[i]
        print('0x%x -> %s +0x%x'%(off,n,off-a))
PY