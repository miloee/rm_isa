import re, subprocess
from collections import Counter
ROOT="/mnt/d/dsh_workspace"
p=subprocess.run([ROOT+"/RM-Tools/sim/rmsim","--elf",ROOT+"/_tmp/cmpbench/dhrystone.rm.elf",
                  "--trace","--trace-from","0","--trace-to","200000"],
                 capture_output=True,text=True)
txt=p.stdout+p.stderr
lines=txt.splitlines()
branch_re=re.compile(r"^step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (\S+)")
pc_cnt=Counter(); mn_cnt=Counter(); steps=0
BR={"beq","bne","blt","bge","bltu","bgeu"}
for ln in lines:
    m=branch_re.match(ln)
    if not m: continue
    steps+=1
    pc=int(m.group(1),16); mn=m.group(2)
    if mn in BR or mn=="bt":
        pc_cnt[pc]+=1; mn_cnt[mn]+=1
print("trace steps:",steps,"cond branches:",sum(pc_cnt.values()),dict(mn_cnt))
open("/tmp/rm-brhist.txt","w").write("\n".join("0x%x %d"%(k,v) for k,v in pc_cnt.most_common()))
for pc,n in pc_cnt.most_common(15):
    print("   0x%x  %d"%(pc,n))
