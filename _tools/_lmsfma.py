import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
src=open(SRC).read()
import re
# 把所有 fmuladd 调用替换成 fadd（保持操作数个数）
def repl(m):
    return 'fadd float ' + m.group(1) + ', ' + m.group(2)
v=re.sub(r'tail call float @llvm\.fmuladd\.f32\(float ([^,]+), float ([^,]+), float [^)]+\)', repl, src)
open(OUT+'/nofma.ll','w').write(v)
r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',OUT+'/nofma.ll','-o','/dev/null'],capture_output=True)
print('nofma rc=',r.returncode)
# 只保留一个 fmuladd 看是否单个就崩
v2=src.replace('tail call float @llvm.fmuladd.f32(float %34, float %31, float 1.200000e+01)','fadd float %34, %31')
open(OUT+'/onefma_removed.ll','w').write(v2)
r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',OUT+'/onefma_removed.ll','-o','/dev/null'],capture_output=True)
print('onefma_removed rc=',r.returncode)
print((r.stderr or '')[:200])