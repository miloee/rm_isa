import re, subprocess
from collections import Counter
ROOT='/mnt/d/dsh_workspace'
p=subprocess.run([ROOT+'/RM-Tools/sim/rmsim','--elf',ROOT+'/_tmp/cmpbench/dhrystone.rm.elf','--trace','--trace-from','0','--trace-to','200000'],capture_output=True,text=True)
txt=p.stdout+p.stderr
j=Counter(); n=0
for ln in txt.splitlines():
    m=re.match(r'^step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (jal|jalr) (r\d+)', ln)
    if not m: continue
    n+=1; j[m.group(3)]+=1
print('RM 动态跳转总数:',n, dict(j))