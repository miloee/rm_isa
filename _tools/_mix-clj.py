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
        if m2 and cur==want: res.append(m2.group(1).split("#")[0].strip().split()[0].rstrip(","))
    return res
def build(ir,tag,triple,extra):
    o="/tmp/"+tag+".o"
    cmd=[BIN+"/llc","-mtriple="+triple,"-O2","-filetype=obj",ir,"-o",o]
    if extra: cmd[3:3]=["-mattr="+extra]
    subprocess.run(cmd,check=True); return o
ALIAS={"li":"addi","mv":"add","j":"jal","ret":"jalr","beqz":"beq","bnez":"bne","c.beqz":"beq","c.bnez":"bne","c.j":"jal","c.jr":"jalr","c.li":"addi","c.mv":"add","c.add":"add","c.addi":"addi","c.sdsp":"sd","c.ldsp":"ld","c.sd":"sd","c.ld":"ld","c.slli":"slli","c.addiw":"addiw","c.swsp":"sw","c.lwsp":"lw","c.srai":"srai","c.srli":"srli","c.andi":"andi","c.sub":"sub","c.and":"and","c.or":"or","c.xor":"xor","c.lui":"lui","c.lw":"lw","c.sw":"sw","c.jalr":"jalr","c.addi4spn":"addi","c.addi16sp":"addi"}
for ir,name in ((ROOT+"/RM-Compiler/build-coremark/core_list_join.ll","core_list_init"),
                (ROOT+"/RM-Compiler/build-coremark/core_list_join.ll","core_bench_list")):
    a=per_fn(build(ir,"rmx","rm",""),name); b=per_fn(build(ir,"rvx","riscv64","+m,+a,+f,+d,+c"),name)
    nb=Counter()
    for k,v in Counter(b).items():
        if k in ("call","tail"): nb["auipc"]+=v; nb["jalr"]+=v
        else: nb[ALIAS.get(k,k)]+=v
    ca=Counter(a)
    print("== %s rm=%d rv=%d d=%+d"%(name,len(a),len(b),len(a)-len(b)))
    for d,k,x,y in sorted(((ca[k]-nb[k],k,ca[k],nb[k]) for k in set(ca)|set(nb)),reverse=True):
        if abs(d)>=2: print("   %-10s rm=%3d rv=%3d d=%+3d"%(k,x,y,d))
