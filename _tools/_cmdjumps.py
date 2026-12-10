import re, subprocess
from collections import Counter
ROOT='/mnt/d/dsh_workspace'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump'
# RM 侧：从 trace 里数跳转，排除启动桩
p=subprocess.run([ROOT+'/RM-Tools/sim/rmsim','--elf',ROOT+'/_tmp/cmpbench/dhrystone.rm.elf','--trace','--trace-from','0','--trace-to','200000'],capture_output=True,text=True)
txt=p.stdout+p.stderr
main_addr=None
out=subprocess.run([B,'-t',ROOT+'/_tmp/cmpbench/dhrystone.rm.elf'],capture_output=True,text=True).stdout
for ln in out.splitlines():
    pp=ln.split()
    if len(pp)>=6 and pp[-1]=='main': main_addr=int(pp[0],16)
rm_j=0
for ln in txt.splitlines():
    m=re.match(r'^step \d+ pc=0x([0-9a-f]+) w=0x[0-9a-f]+ (jal|jalr) ', ln)
    if not m: continue
    if main_addr is None or int(m.group(1),16)>=main_addr: rm_j+=1
print('RM main_addr=0x%x  跳转(排除启动桩)=%d'%(main_addr or 0, rm_j))
# RV 侧：从日志里数跳转，排除启动桩
log=ROOT+'/_tmp/cmpbench/log/dhrystone.rv.log'
LINE=re.compile(r'core\s+\d+:\s+\d+\s+0x([0-9a-f]+)\s+\(0x([0-9a-f]+)\)')
out2=subprocess.run([B,'-t',ROOT+'/_tmp/cmpbench/dhrystone.rv.elf'],capture_output=True,text=True).stdout
main_rv=None
for ln in out2.splitlines():
    pp=ln.split()
    if len(pp)>=6 and pp[-1]=='main': main_rv=int(pp[0],16)
rv_j=0
for ln in open(log, errors='ignore'):
    m=LINE.search(ln)
    if not m: continue
    pc=int(m.group(1),16); insn=int(m.group(2),16)
    if main_rv and pc<main_rv: continue
    j=False
    if (insn&3)==3:
        if (insn&0x7f) in (0x6f,0x67): j=True
    elif (insn&3)==2:
        f3=(insn>>13)&7; rs2f=(insn>>2)&0x1f; rs1f=(insn>>7)&0x1f
        if f3==4 and rs2f==0 and rs1f!=0: j=True
    else:
        if ((insn>>13)&7)==5: j=True
    if j: rv_j+=1
print('RV main_addr=0x%x  跳转(排除启动桩)=%d'%(main_rv or 0, rv_j))