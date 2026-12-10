import re, os, subprocess
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ROOT="/mnt/d/dsh_workspace"
MODS=["coremark/core_main","coremark/core_list_join","coremark/core_matrix","coremark/core_state",
"coremark/core_util","coremark/portme","dhrystone/dhry_pack_1","dhrystone/dhry_pack_2","linpack/linpack"]
def asm(ir,triple,extra):
    cmd=[BIN+"/llc","-mtriple="+triple,"-O2","-filetype=asm",ir,"-o","-"]
    if extra: cmd[3:3]=["-mattr="+extra]
    return subprocess.run(cmd,capture_output=True,text=True,check=True).stdout
tot={"mul_then_add":0,"add_forms":0,"rv_fmadd":0}
for rel in MODS:
    ir=os.path.join(ROOT,"RM-Compiler",rel.split("/")[0].replace("coremark","build-coremark").replace("dhrystone","build").replace("linpack","build-linpack"),"") 
for rel in MODS:
    pass
files=[("RM-Compiler/build-coremark/core_main.ll",),]
paths=["RM-Compiler/build-coremark/core_main.ll","RM-Compiler/build-coremark/core_list_join.ll",
"RM-Compiler/build-coremark/core_matrix.ll","RM-Compiler/build-coremark/core_state.ll",
"RM-Compiler/build-coremark/core_util.ll","RM-Compiler/build-coremark/portme.ll",
"RM-Compiler/build/dhry_pack_1.ll","RM-Compiler/build/dhry_pack_2.ll","RM-Compiler/build-linpack/linpack.ll"]
for p in paths:
    s=asm(os.path.join(ROOT,p),"rm",[])
    lines=[l.strip() for l in s.splitlines() if l.startswith("\t")]
    for i in range(len(lines)-1):
        a=lines[i].split()[0]; b=lines[i+1].split()[0]
        if a.startswith("fmul") and b.startswith("fadd"):
            m1=re.match(r"fmul\.(\w+) (\w+), (\w+), (\w+)",lines[i])
            m2=re.match(r"fadd\.(\w+) (\w+), (\w+), (\w+)",lines[i+1])
            if m1 and m2 and m1.group(1)==m2.group(1):
                tot["mul_then_add"]+=1
                if m2.group(4)==m2.group(2) and m1.group(2)==m2.group(3):
                    tot["add_forms"]+=1
print(tot)
