import re, subprocess
SRC='/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
src=open(SRC).read()
variants={}
variants['A_no_select']=src.replace('%19 = select i1 %17, float %18, float %16','%19 = fadd float %18, %16')
variants['C_no_div']=src.replace('%12 = fdiv double %9, %11','%12 = fadd double %9, %11')
for k,v in variants.items():
    p='/tmp/lms_'+k+'.ll'
    open(p,'w').write(v)
    r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',p,'-o','/dev/null'],capture_output=True)
    print(k,'rc=',r.returncode)