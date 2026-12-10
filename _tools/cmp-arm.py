import re, os, subprocess, sys
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ABIN="/home/milo/rvv-alt/llvm-official/build-aarch64/bin"
ROOT="/mnt/d/dsh_workspace"
OUT=ROOT+"/_tmp/cmp-arm"; os.makedirs(OUT,exist_ok=True)
MODS=[("coremark/core_main","RM-Compiler/build-coremark/core_main.ll"),
("coremark/core_list_join","RM-Compiler/build-coremark/core_list_join.ll"),
("coremark/core_matrix","RM-Compiler/build-coremark/core_matrix.ll"),
("coremark/core_state","RM-Compiler/build-coremark/core_state.ll"),
("coremark/core_util","RM-Compiler/build-coremark/core_util.ll"),
("coremark/portme","RM-Compiler/build-coremark/portme.ll"),
("dhrystone/dhry_pack_1","RM-Compiler/build/dhry_pack_1.ll"),
("dhrystone/dhry_pack_2","RM-Compiler/build/dhry_pack_2.ll"),
("linpack/linpack","RM-Compiler/build-linpack/linpack.ll")]
RM_COND={"beq","bne","blt","bge","bltu","bgeu","bt"}
RM_UNCOND={"jal","jalr","b","j"}
RM_CALL=set()
A64_COND=re.compile(r"^(b\.(eq|ne|lt|gt|le|ge|hi|ls|hs|lo|cs|cc|mi|pl|vs|vc|ne|eq)|cbz|cbnz|tbz|tbnz)$")
A64_UNCOND={"b","br","ret","bl","blr","braa","blraa","braaz","blraaz"}
A64_CALL={"bl","blr","blraa","blraaz"}
RV_COND=re.compile(r"^(c\.)?(beqz|bnez|blez|bgez|bltz|bgtz|beq|bne|blt|bge|bltu|bgeu|bgt|ble|bgtu|bleu)$")
RV_UNCOND={"j","jal","jr","jalr","ret","call","tail","c.j","c.jr","c.jalr","c.jal"}
RV_CALL={"jal","jalr","call","tail","c.jal","c.jalr"}
def disasm(obj):
    od=os.path.join(BIN,"llvm-objdump")
    if "a64_" in obj:
        od=os.path.join(ABIN,"llvm-objdump")
    p=subprocess.run([od,"-d","--no-show-raw-insn",obj],capture_output=True,text=True)
    ins=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if not m: continue
        t=m.group(1).split("#")[0].strip()
        if t: ins.append(t.split()[0].rstrip(","))
    return ins
def build(rel,triple,extra,llc,tag):
    o=os.path.join(OUT,tag+".o")
    cmd=[llc,"-mtriple="+triple,"-O2","-filetype=obj",os.path.join(ROOT,rel),"-o",o]
    if extra: cmd[3:3]=["-mattr="+extra]
    p=subprocess.run(cmd,capture_output=True,text=True)
    if p.returncode!=0:
        print("FAIL",tag,p.stderr[-200:]); return None
    return o
def classify(mns,arch):
    cond=uncond=call=0
    for mn in mns:
        if arch=="rm":
            if mn in RM_COND or mn.startswith("bt"): cond+=1
            if mn in RM_UNCOND:
                uncond+=1
                if mn in RM_CALL: call+=1
        elif arch=="rv":
            if RV_COND.match(mn): cond+=1
            if mn in RV_UNCOND:
                uncond+=1
                if mn in RV_CALL: call+=1
        else:
            if A64_COND.match(mn): cond+=1
            if mn in A64_UNCOND:
                uncond+=1
                if mn in A64_CALL: call+=1
    return len(mns),cond,uncond,call
tot={"rm":[0,0,0,0],"rv":[0,0,0,0],"a64":[0,0,0,0]}
print("%-24s %-22s %-22s %-22s"%("module","RM i/c/j","RV64GC i/c/j","AArch64 i/c/j"))
for name,rel in MODS:
    row={}
    o=build(rel,"rm","",os.path.join(BIN,"llc"),"rm_"+name.replace("/","_")); row["rm"]=classify(disasm(o),"rm")
    o=build(rel,"riscv64","+m,+a,+f,+d,+c",os.path.join(BIN,"llc"),"rv_"+name.replace("/","_")); row["rv"]=classify(disasm(o),"rv")
    o=build(rel,"aarch64","",os.path.join(ABIN,"llc"),"a64_"+name.replace("/","_")); row["a64"]=classify(disasm(o),"a64")
    for k in tot:
        for i in range(4): tot[k][i]+=row[k][i]
    print("%-24s %-22s %-22s %-22s"%(name,
        "%d/%d/%d"%row["rm"][:3],"%d/%d/%d"%row["rv"][:3],"%d/%d/%d"%row["a64"][:3]))
print()
print("%-10s %8s %8s %8s %8s"%("arch","instr","condbr","jumps","calls"))
for k,label in (("rm","RM"),("rv","RV64GC"),("a64","AArch64")):
    i,c,j,cl=tot[k]
    print("%-10s %8d %8d %8d %8d"%(label,i,c,j,cl))
print()
ri,rc,rj,_=tot["rm"]; ai,ac,aj,_=tot["a64"]; vi,vc,vj,_=tot["rv"]
print("RM vs AArch64 : instr %+d (%+.1f%%), condbr %+d, jumps %+d"%(ri-ai,(ri-ai)/ai*100,rc-ac,rj-aj))
print("RM vs RV64GC  : instr %+d (%+.1f%%), condbr %+d, jumps %+d"%(ri-vi,(ri-vi)/vi*100,rc-vc,rj-vj))
print("AArch64 vs RV : instr %+d, condbr %+d, jumps %+d"%(ai-vi,ac-vc,aj-vj))