import re, os, subprocess
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
LLC=BIN+"/llc"; OD=BIN+"/llvm-objdump"
ROOT="/mnt/d/dsh_workspace"
MODS=[("coremark/core_main","RM-Compiler/build-coremark/core_main.ll"),
("coremark/core_list_join","RM-Compiler/build-coremark/core_list_join.ll"),
("coremark/core_matrix","RM-Compiler/build-coremark/core_matrix.ll"),
("coremark/core_state","RM-Compiler/build-coremark/core_state.ll"),
("coremark/core_util","RM-Compiler/build-coremark/core_util.ll"),
("coremark/portme","RM-Compiler/build-coremark/portme.ll"),
("dhrystone/dhry_pack_1","RM-Compiler/build/dhry_pack_1.ll"),
("dhrystone/dhry_pack_2","RM-Compiler/build/dhry_pack_2.ll"),
("linpack/linpack","RM-Compiler/build-linpack/linpack.ll")]
def counts(ir,triple,extra):
    cmd=[LLC,"-mtriple="+triple,"-O2","-filetype=asm",os.path.join(ROOT,ir),"-o","-"]
    if extra: cmd[3:3]=["-mattr="+extra]
    p=subprocess.run(cmd,capture_output=True,text=True)
    assert p.returncode==0,p.stderr[-200:]
    out={}; name=None; buf=0
    for line in p.stdout.splitlines():
        m=re.match(r"^([A-Za-z_][A-Za-z0-9_.$]*):",line)
        if m:
            if name and name.startswith(".L"): pass
            name=m.group(1); buf=0
        elif line.startswith("\t") and name:
            mn=line.split()[0]
            if not mn.startswith("."): buf+=1
        elif line.startswith(".Lfunc_end") and name:
            out[name]=buf; name=None
    return out
tot=0; rows=[]
for name,ir in MODS:
    a=counts(ir,"rm",[]); b=counts(ir,"riscv64","+m,+a,+f,+d,+c")
    for k in a:
        if k in b:
            d=a[k]-b[k]; tot+=d
            rows.append((d,name,k,a[k],b[k]))
rows.sort(reverse=True)
print("TOTAL delta",tot)
print("%-22s %-26s %6s %6s %6s"%("module","function","rm","rv","delta"))
for d,m,k,av,bv in rows[:22]:
    print("%-22s %-26s %6d %6d %+6d"%(m,k,av,bv,d))
print("--- 赢的")
for d,m,k,av,bv in rows[::-1][:10]:
    if d<0: print("%-22s %-26s %6d %6d %+6d"%(m,k,av,bv,d))
