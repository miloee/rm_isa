import re, os, subprocess
OD="/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-objdump"
OUT="/mnt/d/dsh_workspace/_tmp/mixobj"
MODS=["coremark_core_main","coremark_core_list_join","coremark_core_matrix","coremark_core_state",
"coremark_core_util","coremark_portme","dhrystone_dhry_pack_1","dhrystone_dhry_pack_2","linpack_linpack"]
def per_fn(o):
    p=subprocess.run([OD,"-d","--no-show-raw-insn",o],capture_output=True,text=True)
    res={}; cur=None
    for ln in p.stdout.splitlines():
        m=re.match(r"^[0-9a-f]+ <([^>]+)>:",ln)
        if m:
            cur=m.group(1)
            if cur not in res: res[cur]=0
            continue
        if re.match(r"^\s*[0-9a-f]+:\s+\S",ln) and cur:
            res[cur]+=1
    return res
rows=[]; tot=0
for m in MODS:
    a=per_fn(os.path.join(OUT,"rm_"+m+".o")); b=per_fn(os.path.join(OUT,"rv_"+m+".o"))
    for k in a:
        if k in b:
            d=a[k]-b[k]; tot+=d
            rows.append((d,m,k,a[k],b[k]))
rows.sort(reverse=True)
print("TOTAL delta (objdump)",tot)
print("%-24s %-28s %6s %6s %7s"%("module","function","rm","rv","delta"))
for d,m,k,av,bv in rows[:20]:
    print("%-24s %-28s %6d %6d %+7d"%(m,k,av,bv,d))
print("--- 赢的")
for d,m,k,av,bv in rows[::-1][:12]:
    if d<0: print("%-24s %-28s %6d %6d %+7d"%(m,k,av,bv,d))
