import subprocess, re
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
src=open(SRC).read()
# 去掉 fpext：把结果改成 fadd double 0.0, 0.0
a=re.sub(r'(%\w+) = fpext float %\w+ to double', r'\1 = fadd double 0.000000e+00, 0.000000e+00', src)
open(OUT+'/no_fpext.ll','w').write(a)
# 去掉 fptrunc：结果改成 fadd float %4, %4 类型安全的 0.0
b=re.sub(r'(%\w+) = fptrunc double %\w+ to float', r'\1 = fadd float 0.000000e+00, 0.000000e+00', src)
open(OUT+'/no_fptrunc.ll','w').write(b)
for k in ['no_fpext','no_fptrunc']:
    r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',OUT+'/'+k+'.ll','-o','/dev/null'],capture_output=True,text=True)
    print(k,'rc=',r.returncode)