import re, sys, subprocess, os
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin/llc"
ROOT="/mnt/d/dsh_workspace"
MODS=[("core_main","RM-Compiler/build-coremark/core_main.ll"),
("core_list_join","RM-Compiler/build-coremark/core_list_join.ll"),
("core_matrix","RM-Compiler/build-coremark/core_matrix.ll"),
("core_state","RM-Compiler/build-coremark/core_state.ll"),
("core_util","RM-Compiler/build-coremark/core_util.ll"),
("portme","RM-Compiler/build-coremark/portme.ll"),
("dhry_1","RM-Compiler/build/dhry_pack_1.ll"),
("dhry_2","RM-Compiler/build/dhry_pack_2.ll"),
("linpack","RM-Compiler/build-linpack/linpack.ll")]
RV=["-mattr=+m,+a,+f,+d,+c","-code-model=medium"]
def asm(ir,triple,extra):
    cmd=[BIN,"-mtriple="+triple,"-O2"]+extra+[ir,"-o","-"]
    p=subprocess.run(cmd,capture_output=True,text=True)
    assert p.returncode==0,p.stderr[-300:]
    return p.stdout
def mix(text):
    c=Counter()
    for line in text.splitlines():
        if line and line[0]=="\t":
            mn=line.split()[0]
            if not mn.startswith("."): c[mn]+=1
    return c
tot_rm=Counter(); tot_rv=Counter()
for name,rel in MODS:
    ir=os.path.join(ROOT,rel)
    a=mix(asm(ir,"rm",[])); b=mix(asm(ir,"riscv64",RV))
    tot_rm+=a; tot_rv+=b
print("RM total",sum(tot_rm.values()),"RV total",sum(tot_rv.values()),"delta",sum(tot_rm.values())-sum(tot_rv.values()))
rows=[]
keys=set(tot_rm)|set(tot_rv)
for k in keys:
    d=tot_rm[k]-tot_rv[k]
    rows.append((d,k,tot_rm[k],tot_rv[k]))
rows.sort(reverse=True)
print("--- RM 多出的指令（正=RM更多）")
for d,k,r,v in rows[:16]:
    if d>0: print("%-12s rm=%4d rv=%4d d=%+4d"%(k,r,v,d))
print("--- RM 更少的指令")
for d,k,r,v in rows[::-1][:16]:
    if d<0: print("%-12s rm=%4d rv=%4d d=%+4d"%(k,r,v,d))
