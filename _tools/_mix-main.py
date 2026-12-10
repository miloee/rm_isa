import re, os, subprocess
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ROOT="/mnt/d/dsh_workspace"
def per_fn(o, want):
    p=subprocess.run([BIN+"/llvm-objdump","-d","--no-show-raw-insn",o],capture_output=True,text=True)
    res=[]; cur=None
    for ln in p.stdout.splitlines():
        m=re.match(r"^[0-9a-f]+ <([^>]+)>:",ln)
        if m: cur=m.group(1); continue
        m2=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m2 and cur==want:
            res.append(m2.group(1).split("#")[0].strip().split()[0].rstrip(","))
    return res
ir=ROOT+"/RM-Compiler/build-linpack/linpack.ll"
def build(tag,triple,extra):
    o="/tmp/"+tag+".o"
    cmd=[BIN+"/llc","-mtriple="+triple,"-O2","-filetype=obj",ir,"-o",o]
    if extra: cmd[3:3]=["-mattr="+extra]
    subprocess.run(cmd,check=True)
    return o
a=per_fn(build("rm","rm",""),"main"); b=per_fn(build("rv","riscv64","+m,+a,+f,+d,+c"),"main")
print("main: rm=%d rv=%d d=%+d"%(len(a),len(b),len(a)-len(b)))
ca=Counter(a); cb=Counter(b)
ALIAS={"li":"addi","mv":"add","j":"jal","ret":"jalr","beqz":"beq","bnez":"bne","c.beqz":"beq","c.bnez":"bne","c.j":"jal","c.jr":"jalr","c.li":"addi","c.mv":"add","c.add":"add","c.addi":"addi","c.sdsp":"sd","c.ldsp":"ld","c.sd":"sd","c.ld":"ld","c.slli":"slli","c.addiw":"addiw","fmv.d":"mv","fmv.d.x":"mv","fmv.x.d":"mv"}
nb=Counter()
for k,v in cb.items():
    if k in ("call","tail"): nb["auipc"]+=v; nb["jalr"]+=v
    else: nb[ALIAS.get(k,k)]+=v
rows=sorted(((ca[k]-nb[k],k,ca[k],nb[k]) for k in set(ca)|set(nb)),reverse=True)
for d,k,x,y in rows:
    if abs(d)>=2: print("%-12s rm=%4d rv=%4d d=%+4d"%(k,x,y,d))
