import re, sys
from collections import Counter
def main_mix(path):
    out=[]; on=False
    for line in open(path):
        if re.match(r'^main:', line): on=True; continue
        if on and line.startswith('.Lfunc_end'): break
        if on and line.startswith('\t'):
            out.append(line.split()[0])
    return Counter(out)
a=main_mix(sys.argv[1]); b=main_mix(sys.argv[2])
print('rm total',sum(a.values()),'rv total',sum(b.values()))
keys=set(a)|set(b)
for k in sorted(keys,key=lambda k: -(a[k]-b[k])):
    d=a[k]-b[k]
    if abs(d)>=3: print('%-12s rm=%4d rv=%4d d=%+4d'%(k,a[k],b[k],d))
