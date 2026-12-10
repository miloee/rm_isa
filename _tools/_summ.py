import re
rows={}
cur=None
for line in open("/mnt/d/dsh_workspace/_tmp/final-compare.log"):
    m=re.match(r"^(coremark|dhrystone|linpack)/(\S+)\s+(\d+)/\s*(\d+)/\s*(\d+)\s+(\d+)/\s*(\d+)/\s*(\d+)\s+(\d+)/\s*(\d+)/\s*(\d+)",line)
    if m:
        fam=m.group(1)
        d=rows.setdefault(fam,{"rm":[0,0,0],"rv":[0,0,0],"a64":[0,0,0]})
        for i,k in enumerate(("rm","rv","a64")):
            d[k][0]+=int(m.group(3+i*3)); d[k][1]+=int(m.group(4+i*3)); d[k][2]+=int(m.group(5+i*3))
print("%-10s %-18s %-18s %-18s"%("bench","RM i/c/j","RV64GC i/c/j","AArch64 i/c/j"))
for fam,d in rows.items():
    print("%-10s %-18s %-18s %-18s"%(fam,
      "%d/%d/%d"%tuple(d["rm"]),"%d/%d/%d"%tuple(d["rv"]),"%d/%d/%d"%tuple(d["a64"])))
    print("           instr vs RV %+d, condbr %+d, jumps %+d | instr vs ARM %+d"%(
      d["rm"][0]-d["rv"][0], d["rm"][1]-d["rv"][1], d["rm"][2]-d["rv"][2], d["rm"][0]-d["a64"][0]))
