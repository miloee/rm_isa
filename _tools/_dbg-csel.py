import re, os, subprocess
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ROOT="/mnt/d/dsh_workspace"
ir=ROOT+"/RM-Compiler/build-linpack/linpack.ll"
o="/tmp/lp_new.o"
subprocess.run([BIN+"/llc","-mtriple=rm","-O2","-filetype=obj",ir,"-o",o],check=True)
p=subprocess.run([BIN+"/llvm-objdump","-d","--no-show-raw-insn",o],capture_output=True,text=True)
ins=[]
for ln in p.stdout.splitlines():
    m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
    if m: ins.append(re.sub(r"\s+"," ",m.group(1).split("#")[0].strip()))
print("total",len(ins))
print("csel",sum(1 for t in ins if t.startswith("csel")))
print("mv r15",sum(1 for t in ins if t.startswith("mv r15,")))
print("--- fabs:")
i=ins.index("addi r0, r63, 0") if "addi r0, r63, 0" in ins else -1
print("\n".join(ins[i:i+10]) if i>=0 else "pattern not found")
