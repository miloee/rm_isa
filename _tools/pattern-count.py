import re, os, subprocess
from collections import Counter
OD="/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump"
OUT="/mnt/d/dsh_workspace/_tmp/mixobj"
def insns(o):
    p=subprocess.run([OD,"-d","--no-show-raw-insn",o],capture_output=True,text=True)
    r=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if not m: continue
        t=m.group(1).split("#")[0].strip()
        if t: r.append(re.sub(r"\s+"," ",t))
    return r
tot=Counter(); samples=[]
for f in sorted(os.listdir(OUT)):
    if not f.startswith("rm_"): continue
    ins=insns(os.path.join(OUT,f))
    for i,t in enumerate(ins):
        mn=t.split(" ")[0]
        if mn in ("csel","cmov"):
            tot["csel_cmov"]+=1
            if i>0 and re.match(r"^mv r15,",ins[i-1]): tot["csel_with_mv_r15"]+=1
            elif len(samples)<5: samples.append(ins[max(0,i-2):i+1])
        if re.match(r"^mv r15,",t): tot["mv_r15"]+=1
        if re.match(r"^mv r2[01],",t): tot["mv_to_a0_a1"]+=1
        if mn=="addi" and re.search(r", r63,",t) and i+1<len(ins) and ins[i+1].startswith("slli"):
            tot["const_addi_slli"]+=1
    tot["total"]+=len(ins)
for k,v in sorted(tot.items(),key=lambda kv:-kv[1]): print("%-22s %4d"%(k,v))
print("--- csel without preceding mv r15 (samples):")
for s in samples: print("   ",s)
