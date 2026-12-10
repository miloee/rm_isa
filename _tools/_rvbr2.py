import re
from collections import Counter
ROOT="/mnt/d/dsh_workspace"
log=ROOT+"/_tmp/cmpbench/log/dhrystone.rv.log"
LINE=re.compile(r"core\s+\d+:\s+\d+\s+0x([0-9a-f]+)\s+\(0x([0-9a-f]+)\)")
cnt=Counter(); tot=0
for ln in open(log, errors="ignore"):
    m=LINE.search(ln)
    if not m: continue
    pc=int(m.group(1),16); insn=int(m.group(2),16)
    if (insn & 3)==3:
        br = (insn & 0x7f)==0x63
    else:
        br = ((insn>>13)&7)==6
    if br:
        tot+=1; cnt[pc]+=1
lo,hi=0x800010b0,0x800010c2
instrcpy=sum(v for k,v in cnt.items() if lo<=k<hi)
print("total cond branches in log:",tot)
print("strcpy range branches:",instrcpy)
print("strcmp range (0x800010c2-0x800010ec):",sum(v for k,v in cnt.items() if 0x800010c2<=k<0x800010ec))
top=[(k,v) for k,v in cnt.most_common(10)]
print("top:",[("0x%x"%k,v) for k,v in top])
