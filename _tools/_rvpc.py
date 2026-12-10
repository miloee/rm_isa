import re
from collections import Counter
log='/mnt/d/dsh_workspace/_tmp/cmpbench/log/dhrystone.rv.log'
LINE=re.compile(r'core\s+\d+:\s+\d+\s+0x([0-9a-f]+)\s+\(0x([0-9a-f]+)\)')
pc_hits=Counter()
for ln in open(log, errors='ignore'):
    m=LINE.search(ln)
    if not m: continue
    pc_hits[int(m.group(1),16)]+=1
print('strcpy entry 0x800010b0 hits:', pc_hits.get(0x800010b0,0))
print('strcpy 0x800010b2 hits:', pc_hits.get(0x800010b2,0))
print('strcpy 0x800010be hits:', pc_hits.get(0x800010be,0))
print('strcmp entry 0x800010c2 hits:', pc_hits.get(0x800010c2,0))
print('main entry 0x80001154 hits:', pc_hits.get(0x80001154,0))