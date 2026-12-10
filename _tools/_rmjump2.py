import re, subprocess
from collections import Counter
ROOT='/mnt/d/dsh_workspace'
p=subprocess.run([ROOT+'/RM-Tools/sim/rmsim','--elf',ROOT+'/_tmp/cmpbench/dhrystone.rm.elf','--trace','--trace-from','0','--trace-to','200000'],capture_output=True,text=True)
txt=p.stdout+p.stderr
cnt=Counter()
for ln in txt.splitlines():
    m=re.match(r'^step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ jal r0,', ln)
    if m: cnt[int(m.group(1),16)]+=1
sym=[]
out=subprocess.run(['/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump','-t',ROOT+'/_tmp/cmpbench/dhrystone.rm.elf'],capture_output=True,text=True).stdout
for ln in out.splitlines():
    p2=ln.split()
    if len(p2)>=6 and p2[2]=='F':
        try: sym.append((int(p2[0],16), p2[-1]))
        except: pass
sym.sort()
def owner(pc):
    best=None
    for a,n2 in sym:
        if a<=pc: best=n2
        else: break
    return best or '?'
print('jal r0 总次数:',sum(cnt.values()))
for pc,n2 in cnt.most_common(10):
    print('   0x%x %5d %s'%(pc,n2,owner(pc)))