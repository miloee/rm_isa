import re, os, subprocess
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ROOT="/mnt/d/dsh_workspace"
MODS=[("linpack","RM-Compiler/build-linpack/linpack.ll"),
("core_list_join","RM-Compiler/build-coremark/core_list_join.ll"),
("core_main","RM-Compiler/build-coremark/core_main.ll")]
def insns(ir,triple,extra):
    o="/tmp/x.o"
    cmd=[BIN+"/llc","-mtriple="+triple,"-O2","-filetype=obj",ir,"-o",o]
    if extra: cmd[3:3]=["-mattr="+extra]
    subprocess.run(cmd,check=True)
    p=subprocess.run([BIN+"/llvm-objdump","-d","--no-show-raw-insn",o],capture_output=True,text=True)
    r=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m: r.append(re.sub(r"\s+"," ",m.group(1).split("#")[0].strip()))
    return r
for name,rel in MODS:
    ir=os.path.join(ROOT,rel)
    rm=insns(ir,"rm",[]); rv=insns(ir,"riscv64","+m,+a,+f,+d,+c")
    print("== %-16s rm=%d rv=%d d=%+d"%(name,len(rm),len(rv),len(rm)-len(rv)))
    for tag,ins in (("rm",rm),("rv",rv)):
        c=lambda p: sum(1 for t in ins if re.match(p,t))
        print("   %s: mv=%d mv_r15=%d csel=%d fmadd=%d fmul=%d fadd=%d ld=%d sd=%d addi=%d lu12i=%d"%(tag,
          c(r"^mv "),c(r"^mv r15,"),c(r"^csel"),c(r"^fmadd"),c(r"^fmul"),c(r"^fadd"),c(r"^ld "),c(r"^sd "),c(r"^addi"),c(r"^lu12i")))
