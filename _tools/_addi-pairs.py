import re, os, subprocess
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
OUT="/mnt/d/dsh_workspace/_tmp/mixobj"
total=0; pairs=0
for f in sorted(os.listdir(OUT)):
    if not f.startswith("rm_"): continue
    p=subprocess.run([BIN+"/llvm-objdump","-d","--no-show-raw-insn",os.path.join(OUT,f)],capture_output=True,text=True)
    ins=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m: ins.append(re.sub(r"\s+"," ",m.group(1).split("#")[0].strip()))
    total+=len(ins)
    for i in range(len(ins)-1):
        a=ins[i]; b=ins[i+1]
        ma=re.match(r"^addi (\w+), (\w+), (-?\d+)$",a)
        mb=re.match(r"^addi (\w+), (\w+), (-?\d+)$",b)
        if ma and mb and ma.group(1)==mb.group(1) and mb.group(2)==mb.group(1):
            pairs+=1
print("total %d, addi->addi same-reg pairs: %d (可被 12 位 addi 合并成 1 条: %d)"%(total,pairs,pairs))
