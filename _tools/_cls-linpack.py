import re, os, subprocess
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ROOT="/mnt/d/dsh_workspace"
CLS={
 "load":["ld","lw","lh","lhu","lb","lbu","lwu","fld","flw","lh","c.ld","c.lw"],
 "store":["sd","sw","sh","sb","fsd","fsw","c.sd","c.sw"],
 "move":["mv","fmv.d","fmv.s","fmv.x.d","fmv.d.x","fmv.w.x","fmv.x.w"],
 "fp_arith":["fadd.d","fadd.s","fsub.d","fsub.s","fmul.d","fmul.s","fdiv.d","fdiv.s","fmadd.d","fmadd.s","fmsub.d","fnmadd.d","fneg.d","fabs.d","fmin.d","fmax.d"],
 "branches":["beq","bne","blt","bge","bltu","bgeu","bt","c.beqz","c.bnez","cbz","cbnz","b.eq","b.ne","b.lt","b.gt","b.le","b.ge","b.hi","b.ls"],
 "jumps":["jal","jalr","j","jr","ret","call","tail","c.j","c.jr","c.jalr","bl","br","b"],
}
def cls(mn):
    for k,v in CLS.items():
        if mn in v: return k
    return "other"
def insns(ir,triple,extra):
    o="/tmp/y.o"
    cmd=[BIN+"/llc","-mtriple="+triple,"-O2","-filetype=obj",ir,"-o",o]
    if extra: cmd[3:3]=["-mattr="+extra]
    subprocess.run(cmd,check=True)
    p=subprocess.run([BIN+"/llvm-objdump","-d","--no-show-raw-insn",o],capture_output=True,text=True)
    r=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m: r.append(m.group(1).split("#")[0].strip().split()[0].rstrip(","))
    return r
ir=os.path.join(ROOT,"RM-Compiler/build-linpack/linpack.ll")
for tag,triple,extra in (("RM","rm",""),("RV","riscv64","+m,+a,+f,+d,+c")):
    ins=insns(ir,triple,extra); c=Counter(cls(m) for m in ins)
    print("%-3s total=%d %s"%(tag,len(ins),dict(sorted(c.items()))))
