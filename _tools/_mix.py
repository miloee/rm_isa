import glob, os, re, subprocess
BIN='/home/milo/rvv-alt/llvm-official/build-official/bin'
ABIN='/home/milo/rvv-alt/llvm-official/build-aarch64/bin'
D='/mnt/d/dsh_workspace/_tmp/cmp-emb'
def count(obj,is_a64):
    od=os.path.join(ABIN if is_a64 else BIN,'llvm-objdump')
    p=subprocess.run([od,'-d','--no-show-raw-insn',obj],capture_output=True,text=True)
    out={}
    for ln in p.stdout.splitlines():
        m=re.match(r'^\s*[0-9a-f]+:\s*(\S.*)$',ln)
        if not m: continue
        t=m.group(1).split('#')[0].strip()
        if not t: continue
        mn=t.split()[0].rstrip(',')
        if mn.startswith('.'): continue
        out[mn]=out.get(mn,0)+1
    return out
tot={}
for f in glob.glob(D+'/rm_*.o'):
    for k,v in count(f,False).items(): tot[k]=tot.get(k,0)+v
print('RM 指令分布:')
for k,v in sorted(tot.items(),key=lambda x:-x[1])[:16]: print('  %-12s %d'%(k,v))