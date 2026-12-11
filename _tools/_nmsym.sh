#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
nm -C -n $B 2>/dev/null > _tmp/llc.nm
wc -l _tmp/llc.nm
# 用 nm 找最近的符号
sym(){ python3 - "$1" <<'PY'
import sys,bisect
addr=int(sys.argv[1],16)
rows=[]
for ln in open('/mnt/d/dsh_workspace/_tmp/llc.nm'):
    p=ln.split(' ',2)
    if len(p)<3: continue
    try: a=int(p[0],16)
    except: continue
    rows.append((a,p[2].strip()))
rows.sort()
i=bisect.bisect_right(rows,(addr,'\xff'))-1
if i>=0 and rows[i][0]<=addr:
    a,n=rows[i]
    print('0x%x %s+0x%x'%(addr,n,addr-a))
else:
    print('0x%x ?'%addr)
PY
}
for off in 0x1b7cda1 0x1b79bb1 0xcb7ded 0xc30342 0x19983a7 0x17fa312 0x17fbdf1 0x18ebfb2 0x18ee1d0 0x18efbb4; do
  echo -n "$off -> "; sym $off
done