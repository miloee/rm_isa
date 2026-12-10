import re, os, subprocess
from collections import Counter
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
ROOT="/mnt/d/dsh_workspace"
ir=ROOT+"/RM-Compiler/build-linpack/linpack.ll"
o="/tmp/mvtest.o"
subprocess.run([BIN+"/llc","-mtriple=rm","-O2","-filetype=obj",ir,"-o",o],check=True)
p=subprocess.run([BIN+"/llvm-objdump","-d","--no-show-raw-insn",o],capture_output=True,text=True)
cur=None; res=[]
for ln in p.stdout.splitlines():
    m=re.match(r"^[0-9a-f]+ <([^>]+)>:",ln)
    if m: cur=m.group(1); continue
    m2=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
    if m2 and cur=="main": res.append(re.sub(r"\s+"," ",m2.group(1).split("#")[0].strip()))
print("main insns:",len(res))
print("first 5:",res[:5])
mv=[t for t in res if t.startswith("mv ")]
print("mv:",len(mv))
c=Counter()
for t in mv:
    d=int(re.match(r"mv r(\d+),",t).group(1))
    if 21<=d<=28: c["arg/ret r21-r28"]+=1
    elif 8<=d<=14 or d==19 or 29<=d<=36: c["callee-saved"]+=1
    elif d>=15: c["other>=15"]+=1
    else: c["low r0-r7"]+=1
print(dict(c))
