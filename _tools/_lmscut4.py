import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
lines=open(SRC).read().splitlines()
ks=[i for i,l in enumerate(lines) if l.startswith('define') and '@kmain(' in l][0]
end=[i for i in range(ks,len(lines)) if lines[i].startswith('}')][0]
body=lines[ks:end+1]
i28=[i for i,l in enumerate(body) if l.strip().startswith('28:')][0]
# 新函数体：entry 直接跳 28
body2=['define dso_local noundef signext i32 @kmain() local_unnamed_addr #1 {','  br label %28']+body[i28:]
out=lines[:ks]+body2+lines[end+1:]
p=OUT+'/onlyloop2.ll'
open(p,'w').write('\n'.join(out))
for opt in ['-O0','-O2']:
    r=subprocess.run([B,'-mtriple=rm',opt,'-filetype=obj',p,'-o','/dev/null'],capture_output=True,text=True)
    print('onlyloop2',opt,'rc=',r.returncode)