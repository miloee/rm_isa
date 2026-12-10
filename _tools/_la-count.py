import re, os, subprocess
BIN="/home/milo/rvv-alt/llvm-official/build-official/bin"
OUT="/mnt/d/dsh_workspace/_tmp/mixobj"
tot_auipc=0; tot_self0=0; tot_ins=0
for f in sorted(os.listdir(OUT)):
    if not f.startswith("rm_"): continue
    p=subprocess.run([BIN+"/llvm-objdump","-d","--no-show-raw-insn",os.path.join(OUT,f)],capture_output=True,text=True)
    ins=[]
    for ln in p.stdout.splitlines():
        m=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m: ins.append(re.sub(r"\s+"," ",m.group(1).split("#")[0].strip()))
    tot_ins+=len(ins)
    tot_auipc+=sum(1 for t in ins if t.startswith("auipc"))
    tot_self0+=sum(1 for t in ins if re.match(r"addi (\w+), \1, 0$",t))
print("total insns %d  auipc %d  addi rd,rd,0 %d"%(tot_ins,tot_auipc,tot_self0))
print("若 LA 从 3 条降到 2 条，可省 ~%d 条 (%.1f%%)"%(tot_self0, tot_self0/tot_ins*100))
