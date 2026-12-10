import re
from collections import Counter
log='/mnt/d/dsh_workspace/_tmp/cmpbench/log/dhrystone.rv.log'
tohost=0x80001F70
LINE=re.compile(r'core\s+\d+:\s+\d+\s+0x([0-9a-f]+)\s+\(0x([0-9a-f]+)\)')
c=Counter(); steps=0
for ln in open(log, errors='ignore'):
    m=LINE.search(ln)
    if not m: continue
    pc=int(m.group(1),16); insn=int(m.group(2),16)
    if pc < 0x80000000: continue
    if ' mem ' in ln:
        mm=re.search(r'mem\s+0x([0-9a-f]+)', ln)
        if mm and int(mm.group(1),16)==tohost: break
    steps+=1
    if (insn & 3)==3:
        opc=insn & 0x7f
        if opc==0x6f: c['jal']+=1
        elif opc==0x67: c['jalr']+=1
    else:
        funct3=(insn>>13)&7; bit12=(insn>>12)&1
        if funct3==5: c['c.j']+=1
        elif funct3==4 and bit12==0: c['c.jr']+=1
        elif funct3==4 and bit12==1: c['c.jalr']+=1
print('steps',steps,dict(c),'total jumps',sum(c.values()))