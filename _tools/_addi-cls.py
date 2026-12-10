import re, subprocess
B="/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump"
def per_fn(o, want):
    p=subprocess.run([B,"-d","--no-show-raw-insn",o],capture_output=True,text=True)
    res=[]; cur=None
    for ln in p.stdout.splitlines():
        m=re.match(r"^[0-9a-f]+ <([^>]+)>:",ln)
        if m: cur=m.group(1); continue
        m2=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m2 and cur==want: res.append(re.sub(r"\s+"," ",m2.group(1).split("#")[0].strip()))
    return res
for o,name in (("/tmp/rm.o","RM"),("/tmp/rv.o","RV")):
    ins=per_fn(o,"main")
    addi=[t for t in ins if t.startswith("addi")]
    c0=[t for t in ins if re.match(r"addi \w+, (r63|zero),",t)]
    self0=[t for t in ins if re.match(r"addi (\w+), \1, 0$",t)]
    print("%s main addi=%d  from-zero=%d  self+0=%d"%(name,len(addi),len(c0),len(self0)))
