import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
lines=open(SRC).read().splitlines()
ks=[i for i,l in enumerate(lines) if l.startswith('define') and '@kmain(' in l][0]
end=[i for i in range(ks,len(lines)) if lines[i].startswith('}')][0]
body=lines[ks:end+1]
# 简化策略：把 23 块最后的 'br i1 %27, label %28, label %1' 改成 ret，删掉 28 之后所有块但保留 phi 合法性
i27=[i for i,l in enumerate(body) if 'br i1 %27' in l][0]
body2=body[:i27+1]
body2=[b.replace('br i1 %27, label %28, label %1','ret i32 0') for b in body2]
out=lines[:ks]+body2+['}']+lines[end+1:]
p=OUT+'/loop1only.ll'
open(p,'w').write('\n'.join(out))
r=subprocess.run([B,'-mtriple=rm','-O0','-filetype=obj',p,'-o','/dev/null'],capture_output=True,text=True)
print('loop1only O0 rc=',r.returncode)
print((r.stderr or '')[:200])