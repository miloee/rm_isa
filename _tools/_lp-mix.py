import re, os, subprocess
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ROOT="/mnt/d/dsh_workspace"
ALIAS={"li":"addi","mv":"add","j":"jal","ret":"jalr","beqz":"beq","bnez":"bne","c.beqz":"beq","c.bnez":"bne","c.j":"jal","c.jr":"jalr","c.li":"addi","c.mv":"add","c.add":"add","c.addi":"addi","c.sdsp":"sd","c.ldsp":"ld","c.sd":"sd","c.ld":"ld","c.slli":"slli","c.addiw":"addiw","c.swsp":"sw","c.lwsp":"lw","c.srai":"srai","c.srli":"srli","c.andi":"andi","c.sub":"sub","c.and":"and","c.or":"or","c.xor":"xor","c.lui":"lui","c.lw":"lw","c.sw":"sw","c.jalr":"jalr","c.addi4spn":"addi","c.addi16sp":"addi","c.ldsp":"ld","c.sdsp":"sd","fmv.d":"fp_mov","fmv.d.x":"fp_mov","fmv.x.d":"fp_mov","fld":"ld","fsd":"sd","flw":"lw","fsw":"sw","fneg.d":"fsgnj","fabs.d":"fsgnj"}
def insns(ir,triple,extra):
    o="/tmp/z.o"
    cmd=[BIN+"/llc","-mtriple="+triple,"-O2","-filetype=obj",ir,"-o",o]
    if extra: cmd[3:3]=["-mattr="+extra]
    subprocess.run(cmd,check=True)
    p=subprocess.run([BIN+"/llvm-objdump","-d","--no-show-raw-insn",o],capture_output=True,text=True)
    r=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m: r.append(m.group(1).split("#")[0].strip().split()[0].rstrip(","))
    return r
def norm(ins, isrv):
    c=Counter()
    for k in ins:
        if isrv:
            if k in ("call","tail"): c["auipc"]+=1; c["jalr"]+=1; continue
            c[ALIAS.get(k,k)]+=1
        else:
            if k=="mv": c["add"]+=1
            else: c[k]+=1
    return c
ir=ROOT+"/RM-Compiler/build-linpack/linpack.ll"
a=norm(insns(ir,"rm",""),False); b=norm(insns(ir,"riscv64","+m,+a,+f,+d,+c"),True)
print("RM %d  RV %d  delta %+d"%(sum(a.values()),sum(b.values()),sum(a.values())-sum(b.values())))
for d,k,x,y in sorted(((a[k]-b[k],k,a[k],b[k]) for k in set(a)|set(b)),reverse=True)[:14]:
    if d>0: print("  %-10s rm=%4d rv=%4d d=%+4d"%(k,x,y,d))
print("  ---")
for d,k,x,y in sorted(((a[k]-b[k],k,a[k],b[k]) for k in set(a)|set(b)))[:12]:
    if d<0: print("  %-10s rm=%4d rv=%4d d=%+4d"%(k,x,y,d))
