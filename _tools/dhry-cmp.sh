#!/bin/bash
set -uo pipefail
cd /mnt/d/dsh_workspace
BIN=/home/milo/rvv-alt/llvm-official/build-official/bin
D=_tmp/dhrycmp; mkdir -p $D
for f in dhry_pack_1 dhry_pack_2; do
  $BIN/llc -mtriple=rm -O2 RM-Compiler/build/$f.ll -o $D/$f.rm.s
  $BIN/llc -mtriple=riscv64 -mattr=+m,+a,+f,+d,+c -code-model=medium -O2 RM-Compiler/build/$f.ll -o $D/$f.rv.s
done
rm -f $D/all.rm.s $D/all.rv.s; cat $D/*.rm.s > $D/all.rm.s; cat $D/*.rv.s > $D/all.rv.s
echo '=== per-function instruction counts (rm rv) ==='
python3 - <<'EOF'
import re,collections
def counts(path):
    out={}; name=None; buf=[]
    for line in open(path):
        m=re.match(r'^([A-Za-z_][A-Za-z0-9_]*):',line)
        if m: name=m.group(1); buf=[]
        if line.startswith('\t') and name and not line.startswith('\t.'):
            buf.append(line.split()[0])
        if line.startswith('.Lfunc_end') and name:
            out[name]=len(buf); name=None
    return out
rm=counts('_tmp/dhrycmp/all.rm.s'); rv=counts('_tmp/dhrycmp/all.rv.s')
rows=[(k,rm.get(k,0),rv.get(k,0)) for k in rm if k in rv]
rows.sort(key=lambda t:-(t[1]-t[2]))
for k,a,b in rows[:14]: print('%-28s %5d %5d  %+d'%(k,a,b,a-b))
print('TOTAL', sum(a for _,a,_ in rows), sum(b for _,_,b in rows))
EOF
