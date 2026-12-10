import re, os, subprocess
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
LLC=BIN+"/llc"; OD=BIN+"/llvm-objdump"
ROOT="/mnt/d/dsh_workspace"
OUT=ROOT+"/_tmp/mixobj"; os.makedirs(OUT,exist_ok=True)
MODS=[("coremark/core_main","RM-Compiler/build-coremark/core_main.ll"),
("coremark/core_list_join","RM-Compiler/build-coremark/core_list_join.ll"),
("coremark/core_matrix","RM-Compiler/build-coremark/core_matrix.ll"),
("coremark/core_state","RM-Compiler/build-coremark/core_state.ll"),
("coremark/core_util","RM-Compiler/build-coremark/core_util.ll"),
("coremark/portme","RM-Compiler/build-coremark/portme.ll"),
("dhrystone/dhry_pack_1","RM-Compiler/build/dhry_pack_1.ll"),
("dhrystone/dhry_pack_2","RM-Compiler/build/dhry_pack_2.ll"),
("linpack/linpack","RM-Compiler/build-linpack/linpack.ll")]
def build(rel,triple,extra,tag):
    o=os.path.join(OUT,tag+".o")
    cmd=[LLC,"-mtriple="+triple,"-O2","-filetype=obj",os.path.join(ROOT,rel),"-o",o]
    if extra: cmd[3:3]=["-mattr="+extra]
    p=subprocess.run(cmd,capture_output=True,text=True)
    assert p.returncode==0,p.stderr[-200:]
    return o
def mix(o):
    p=subprocess.run([OD,"-d","--no-show-raw-insn",o],capture_output=True,text=True)
    c=Counter()
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if not m: continue
        t=m.group(1).split("#")[0].strip()
        if not t: continue
        c[t.split()[0].rstrip(",")]+=1
    return c
rm=Counter(); rv=Counter()
for name,rel in MODS:
    a=mix(build(rel,"rm","","rm_"+name.replace("/","_")))
    b=mix(build(rel,"riscv64","+m,+a,+f,+d,+c","rv_"+name.replace("/","_")))
    rm+=a; rv+=b
print("RM",sum(rm.values()),"RV64GC",sum(rv.values()),"delta",sum(rm.values())-sum(rv.values()))
rows=sorted(((rm[k]-rv[k],k,rm[k],rv[k]) for k in set(rm)|set(rv)),reverse=True)
print("--- RM 更多")
for d,k,a,b in rows[:20]:
    if d>0: print("%-12s rm=%4d rv=%4d d=%+4d"%(k,a,b,d))
print("--- RM 更少")
for d,k,a,b in rows[::-1][:20]:
    if d<0: print("%-12s rm=%4d rv=%4d d=%+4d"%(k,a,b,d))
