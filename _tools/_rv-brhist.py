import re, subprocess
from collections import Counter
ROOT="/mnt/d/dsh_workspace"
log=ROOT+"/_tmp/cmpbench/log/dhrystone.rv.log"
LINE=re.compile(r"core\s+\d+:\s+\d+\s+0x([0-9a-f]+)\s+\(0x([0-9a-f]+)\)")
pc_cnt=Counter(); steps=0
for ln in open(log, errors="ignore"):
    m=LINE.search(ln)
    if not m: continue
    pc=int(m.group(1),16); insn=int(m.group(2),16)
    steps+=1
    if (insn & 3)==3:
        if (insn & 0x7f)==0x63: pc_cnt[pc]+=1
    else:
        funct3=(insn>>13)&7
        if funct3==6: pc_cnt[pc]+=1
print("RV steps:",steps,"condbr:",sum(pc_cnt.values()))
# symbols
sym=[]
out=subprocess.run(["/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump","-t",
                    ROOT+"/_tmp/cmpbench/dhrystone.rv.elf"],capture_output=True,text=True).stdout
for ln in out.splitlines():
    p=ln.split()
    if len(p)>=6 and p[2]=="F":
        try: sym.append((int(p[0],16), p[-1]))
        except: pass
sym.sort()
def owner(pc):
    best=None
    for a,n in sym:
        if a<=pc: best=(a,n)
        else: break
    return best[1] if best else "?"
print("RV top branch PCs:")
for pc,n in pc_cnt.most_common(15):
    print("   0x%x  %5d  %s"%(pc,n,owner(pc)))
