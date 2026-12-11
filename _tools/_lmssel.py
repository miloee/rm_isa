import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
src=open(SRC).read()
tests={}
tests['no_sel19']=src.replace('%19 = select i1 %17, float %18, float %16','%19 = fadd float %18, %16')
tests['no_sel46']=src.replace('%46 = select i1 %44, float %45, float %43','%46 = fadd float %45, %43')
tests['no_both']=tests['no_sel46'].replace('%19 = select i1 %17, float %18, float %16','%19 = fadd float %18, %16')
tests['no_fext']=src.replace('%9 = fpext float %8 to double','%9 = fadd double 0.000000e+00, 0.000000e+00')
for k,v in tests.items():
    p=OUT+'/'+k+'.ll'
    open(p,'w').write(v)
    r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',p,'-o','/dev/null'],capture_output=True)
    print(k,'rc=',r.returncode)