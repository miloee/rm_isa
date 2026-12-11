import re, subprocess, os
BIN='/home/milo/rvv-alt/llvm-official/build-official/bin'
ROOT='/mnt/d/dsh_workspace'
mods=[('coremark/core_main','RM-Compiler/build-coremark/core_main.ll'),
      ('coremark/core_list_join','RM-Compiler/build-coremark/core_list_join.ll'),
      ('dhrystone/dhry_pack_1','RM-Compiler/build/dhry_pack_1.ll'),
      ('linpack/linpack','RM-Compiler/build-linpack/linpack.ll')]
for name,rel in mods:
    o=ROOT+'/_tmp/ldp/'+name.replace('/','_')+'.o'
    p=subprocess.run([BIN+'/llvm-objdump','-d','--no-show-raw-insn',o],capture_output=True,text=True)
    ins=[]
    for ln in p.stdout.splitlines():
        m=re.match(r'^\s*[0-9a-f]+:\s*(\S.*)$',ln)
        if not m: continue
        t=m.group(1).split('#')[0].strip()
        if t: ins.append(t)
    # 所有 ld/sd 邻居对（同基址、偏移差8），不管寄存器是否连续
    cand=0; regadj=0
    for i in range(len(ins)-1):
        a=re.match(r'^(ld|sd)\s+(\w+),\s*(-?\d+)\((\w+)\)',ins[i])
        b=re.match(r'^(ld|sd)\s+(\w+),\s*(-?\d+)\((\w+)\)',ins[i+1])
        if not a or not b: continue
        if a.group(1)!=b.group(1) or a.group(4)!=b.group(4): continue
        if int(b.group(3))!=int(a.group(3))+8: continue
        cand+=1
        r1=int(a.group(2)[1:]); r2=int(b.group(2)[1:])
        if r2==r1+1: regadj+=1
    print('%-26s cand=%d already-adj=%d' % (name,cand,regadj))