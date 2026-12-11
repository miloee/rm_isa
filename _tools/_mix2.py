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
for tag,is_a64,label in (('rm',False,'RM'),('a64',True,'AArch64'),('rv',False,'RV64GC')):
    tot={}
    for f in glob.glob(D+'/'+tag+'_*.o'):
        for k,v in count(f,is_a64).items(): tot[k]=tot.get(k,0)+v
    s=sum(tot.values())
    top=sorted(tot.items(),key=lambda x:-x[1])[:8]
    print('%-8s total=%d  %s' % (label, s, ' '.join('%s=%d'%(k,v) for k,v in top)))