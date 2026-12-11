import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
lines=open(SRC).read().splitlines()
ks=[i for i,l in enumerate(lines) if l.startswith('define') and '@kmain(' in l][0]
end=[i for i in range(ks,len(lines)) if lines[i].startswith('}')][0]
out=['kmain %d..%d'%(ks,end)]
for i in range(ks,end+1):
    out.append('%d %s'%(i,lines[i]))
open('/mnt/d/dsh_workspace/_tmp/lmsbis/kmain.txt','w').write('\n'.join(out))
print('ok')