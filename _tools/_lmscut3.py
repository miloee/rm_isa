import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
lines=open(SRC).read().splitlines()
ks=[i for i,l in enumerate(lines) if l.startswith('define') and '@kmain(' in l][0]
end=[i for i in range(ks,len(lines)) if lines[i].startswith('}')][0]
body=lines[ks:end+1]
i28=[i for i,l in enumerate(body) if l.strip().startswith('28:')][0]
print('28 at',i28, body[i28][:40])
body2=body[:i28]+['28:','  ret i32 0','}']
out=lines[:ks]+body2+lines[end+1:]
p=OUT+'/noloop2.ll'
open(p,'w').write('\n'.join(out))
r=subprocess.run([B,'-mtriple=rm','-O0','-filetype=obj',p,'-o','/dev/null'],capture_output=True,text=True)
print('noloop2 O0 rc=',r.returncode)
r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',p,'-o','/dev/null'],capture_output=True,text=True)
print('noloop2 O2 rc=',r.returncode)