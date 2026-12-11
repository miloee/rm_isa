#!/bin/bash
cd /mnt/d/dsh_workspace
B=/home/milo/rvv-alt/llvm-official/build-official/bin
# 用 -mattr 关闭 fma 合法化？没有开关。改为测试：把 llvm.fmuladd 全部换成 fmul+fadd
python3 - <<'PY'
import re, subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
src=open(SRC).read()
# 把 fmuladd(a,b,c) 展开成 fadd(fmul(a,b),c)，用新 SSA 名
lines=src.splitlines()
res=[]; n=0
for ln in lines:
    m=re.search(r'(\s*)(%\w+) = tail call float @llvm\.fmuladd\.f32\(float ([^,]+), float ([^,]+), float ([^)]+)\)', ln)
    if m:
        ind, dst, a, b, c = m.groups()
        t='%fma_tmp_%d'%n; n+=1
        res.append('%s%s = fmul float %s, %s'%(ind,t,a,b))
        res.append('%s%s = fadd float %s, %s'%(ind,dst,t,c))
    else:
        res.append(ln)
open(OUT+'/nofma2.ll','w').write('\n'.join(res))
r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',OUT+'/nofma2.ll','-o','/dev/null'],capture_output=True,text=True)
print('nofma2 rc=',r.returncode)
print((r.stderr or '')[:200])
PY