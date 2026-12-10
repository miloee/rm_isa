import re, subprocess
B="/home/milo/rvv-alt/llvm-official/build-official/bin"
def per_fn(o, want):
    p=subprocess.run([B+"/llvm-objdump","-d","--no-show-raw-insn",o],capture_output=True,text=True)
    res=[]; cur=None
    for ln in p.stdout.splitlines():
        m=re.match(r"^[0-9a-f]+ <([^>]+)>:",ln)
        if m: cur=m.group(1); continue
        m2=re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$",ln)
        if m2 and cur==want: res.append(re.sub(r"\s+"," ",m2.group(1).split("#")[0].strip()))
    return res
for tag,triple in (("RM","rm"),("RV","riscv64")):
    o="/tmp/dh_"+tag+".o"
    cmd=[B+"/llc","-mtriple="+triple,"-O2","-filetype=obj","/mnt/d/dsh_workspace/RM-Compiler/build/dhry_pack_1.ll","-o",o]
    if triple!="rm": cmd[3:3]=["-mattr=+m,+a,+f,+d,+c","-code-model=medium"]
    subprocess.run(cmd,check=True)
    ins=per_fn(o,"main")
    br=[t for t in ins if re.match(r"^(beq|bne|blt|bge|bltu|bgeu|bt|beqz|bnez|blez|bgez|bltz|bgtz)",t.split()[0])]
    print("%s main: %d insns, %d condbr"%(tag,len(ins),len(br)))
