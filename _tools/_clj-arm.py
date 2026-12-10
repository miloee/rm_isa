import re, os, subprocess
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ABIN="/home/milo/rvv-alt/llvm-official/build-aarch64/bin"
ROOT="/mnt/d/dsh_workspace"
def insns(tool, od, ir, triple):
    o="/tmp/cc.o"
    subprocess.run([tool,"-mtriple="+triple,"-O2","-filetype=obj",ir,"-o",o],check=True)
    p=subprocess.run([od,"-d","--no-show-raw-insn",o],capture_output=True,text=True)
    r=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m: r.append(m.group(1).split("#")[0].strip().split()[0].rstrip(","))
    return r
ir=os.path.join(ROOT,"RM-Compiler/build-coremark/core_list_join.ll")
a=insns(BIN+"/llc",BIN+"/llvm-objdump",ir,"rm")
b=insns(ABIN+"/llc",ABIN+"/llvm-objdump",ir,"aarch64")
print("core_list_join: RM %d  A64 %d  delta %+d"%(len(a),len(b),len(a)-len(b)))
ca=Counter(a); cb=Counter(b)
print("--- RM 指令分布 top15:")
for k,v in ca.most_common(15): print("   %-10s %4d"%(k,v))
print("--- A64 指令分布 top15:")
for k,v in cb.most_common(15): print("   %-10s %4d"%(k,v))
print("--- A64 有而 RM 没有的（按数量）:")
for k,v in cb.most_common(30):
    if ca[k]==0: print("   %-10s a64=%4d"%(k,v))
