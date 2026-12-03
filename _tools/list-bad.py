#!/usr/bin/env python3
import csv, re, subprocess, sys
LLVMMC='/home/milo/rvv-alt/llvm-project/build-rm/bin/llvm-mc'
CSV='/mnt/d/dsh_workspace/RM-Test-Vectors.csv'
rows=[]
with open(CSV, newline='', encoding='utf-8') as f:
    for r in csv.DictReader(f):
        rows.append((r['mnemonic'], re.sub(r'\+(?=\d)','',r['assembly']), int(r['encoding'],16)))
enc_re=re.compile(r'encoding: \[([^\]]+)\]')
bad=[]
for mn, asm, exp in rows:
    open('/tmp/rm-one.s','w').write('\t'+asm+'\n')
    try:
        out=subprocess.run([LLVMMC,'-triple=rm','-show-encoding','/tmp/rm-one.s'],capture_output=True,text=True,timeout=10)
    except Exception as e:
        bad.append((mn,asm,'exception '+str(e))); continue
    m=enc_re.search(out.stdout)
    if not m:
        bad.append((mn,asm,out.stderr.strip().split(chr(10))[0] if out.stderr else 'no encoding')); continue
    word=0
    for i,b in enumerate(m.group(1).split(',')): word += int(b.strip(),16) << (8*i)
    if word & 0xffffffff != exp:
        bad.append((mn,asm,'mismatch exp='+hex(exp)+' got='+hex(word & 0xffffffff)))
print('unsupported/mismatch:', len(bad))
for b in bad: print(b[0].ljust(14), b[1].ljust(30), b[2][:80])
