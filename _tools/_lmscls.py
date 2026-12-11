import subprocess
SRC='/mnt/d/dsh_workspace/_tmp/lmsbis/kmonly.ll'
B='/home/milo/rvv-alt/llvm-official/build-official/bin/llc'
OUT='/mnt/d/dsh_workspace/_tmp/lmsbis'
src=open(SRC).read()
tests={}
tests['no_fpext']=src.replace('fpext float','sitofp i32 0 to float').replace('to double','')
tests['no_fptrunc']=src.replace('fptrunc double','fadd double').replace(' to float','')
tests['no_fdiv']=src.replace('fdiv double','fadd double')
for k,v in tests.items():
    p=OUT+'/'+k+'.ll'
    open(p,'w').write(v)
    r=subprocess.run([B,'-mtriple=rm','-O2','-filetype=obj',p,'-o','/dev/null'],capture_output=True,text=True)
    print(k,'rc=',r.returncode,'|',(r.stderr or '')[:120].replace(chr(10),' '))