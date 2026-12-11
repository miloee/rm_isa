import re, subprocess, glob, os
BIN='/home/milo/rvv-alt/llvm-official/build-official/bin'
ROOT='/mnt/d/dsh_workspace'
mods=[('coremark/core_main','RM-Compiler/build-coremark/core_main.ll'),
      ('coremark/core_list_join','RM-Compiler/build-coremark/core_list_join.ll'),
      ('coremark/core_matrix','RM-Compiler/build-coremark/core_matrix.ll'),
      ('coremark/core_state','RM-Compiler/build-coremark/core_state.ll'),
      ('coremark/core_util','RM-Compiler/build-coremark/core_util.ll'),
      ('coremark/portme','RM-Compiler/build-coremark/portme.ll'),
      ('dhrystone/dhry_pack_1','RM-Compiler/build/dhry_pack_1.ll'),
      ('dhrystone/dhry_pack_2','RM-Compiler/build/dhry_pack_2.ll'),
      ('linpack/linpack','RM-Compiler/build-linpack/linpack.ll')]
os.makedirs(ROOT+'/_tmp/ldp',exist_ok=True)
tot_pairs=0
for name,rel in mods:
    o=ROOT+'/_tmp/ldp/'+name.replace('/','_')+'.o'
    subprocess.run([BIN+'/llc','-mtriple=rm','-O2','-filetype=obj',ROOT+'/'+rel,'-o',o],capture_output=True)
    p=subprocess.run([BIN+'/llvm-objdump','-d','--no-show-raw-insn',o],capture_output=True,text=True)
    ins=[]
    for ln in p.stdout.splitlines():
        m=re.match(r'^\s*[0-9a-f]+:\s*(\S.*)$',ln)
        if not m: continue
        t=m.group(1).split('#')[0].strip()
        if t: ins.append(t)
    # 相邻两条都是 ld/sd，同基址，rd1+1==rd2，偏移连续
    pairs=0
    for i in range(len(ins)-1):
        a=re.match(r'^(ld|sd)\s+(\w+),\s*(-?\d+)\((\w+)\)',ins[i])
        b=re.match(r'^(ld|sd)\s+(\w+),\s*(-?\d+)\((\w+)\)',ins[i+1])
        if not a or not b: continue
        if a.group(1)!=b.group(1): continue
        if a.group(4)!=b.group(4): continue
        r1=int(a.group(2)[1:]); r2=int(b.group(2)[1:])
        if r2!=r1+1: continue
        if int(b.group(3))!=int(a.group(3))+8: continue
        pairs+=1
    tot_pairs+=pairs
    print('%-26s pairs=%d len=%d' % (name,pairs,len(ins)))
print('total adjacent ld/sd pairs ready for ldp/stp:',tot_pairs)