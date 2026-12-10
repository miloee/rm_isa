import re, os, subprocess
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
OD=BIN+"/llvm-objdump"
OUT="/mnt/d/dsh_workspace/_tmp/mixobj"
# RV 伪指令 -> 真实指令（RM 的 InstPrinter 不打印这些别名，必须先归一化才能公平对比）
RV_ALIAS={
 "li":"addi","mv":"add","not":"xori","neg":"sub","sext.w":"addiw","zext.w":"add.uw",
 "j":"jal","jr":"jalr","ret":"jalr","nop":"addi",
 "beqz":"beq","bnez":"bne","blez":"bge","bgez":"bge","bltz":"blt","bgtz":"blt",
 "bgt":"blt","ble":"bge","bgtu":"bltu","bleu":"bgeu","seqz":"sltiu","snez":"sltu",
}
RV_C={"c.li":"addi","c.mv":"add","c.j":"jal","c.jr":"jalr","c.jalr":"jalr","c.nop":"addi",
 "c.beqz":"beq","c.bnez":"bne","c.lui":"lui","c.addi4spn":"addi","c.addi":"addi",
 "c.add":"add","c.sub":"sub","c.and":"and","c.or":"or","c.xor":"xor","c.slli":"slli",
 "c.srli":"srli","c.srai":"srai","c.lw":"lw","c.sw":"sw","c.ld":"ld","c.sd":"sd",
 "c.addiw":"addiw","c.andi":"andi","c.ldsp":"ld","c.sdsp":"sd","c.lwsp":"lw","c.swsp":"sw"}
def norm_rv(mn):
    if mn in ("call","tail"): return ["auipc","jalr"]
    if mn in RV_ALIAS: return [RV_ALIAS[mn]]
    if mn in RV_C: return [RV_C[mn]]
    return [mn]
def mix(o, is_rv):
    p=subprocess.run([OD,"-d","--no-show-raw-insn",o],capture_output=True,text=True)
    c=Counter()
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if not m: continue
        t=m.group(1).split("#")[0].strip()
        if not t: continue
        mn=t.split()[0].rstrip(",")
        if is_rv:
            for x in norm_rv(mn): c[x]+=1
        else:
            c[mn]+=1
    return c
rm=Counter(); rv=Counter()
for f in sorted(os.listdir(OUT)):
    if f.startswith("rm_"): rm+=mix(os.path.join(OUT,f),False)
    else: rv+=mix(os.path.join(OUT,f),True)
print("RM",sum(rm.values()),"RV64GC(normalised)",sum(rv.values()),"delta",sum(rm.values())-sum(rv.values()))
rows=sorted(((rm[k]-rv[k],k,rm[k],rv[k]) for k in set(rm)|set(rv)),reverse=True)
print("--- RM 更多")
for d,k,a,b in rows[:18]:
    if d>0: print("%-12s rm=%4d rv=%4d d=%+4d"%(k,a,b,d))
print("--- RM 更少")
for d,k,a,b in rows[::-1][:18]:
    if d<0: print("%-12s rm=%4d rv=%4d d=%+4d"%(k,a,b,d))
