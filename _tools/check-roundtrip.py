#!/usr/bin/env python3
# RM 反汇编往返校验：CSV 汇编 -> 编码 -> 反汇编 -> 再汇编，比较 mnemonic 与编码。
import csv, re, subprocess, sys

MC = '/home/milo/rvv-alt/llvm-project/build-rm/bin/llvm-mc'
CSV = '/mnt/d/dsh_workspace/RM-Test-Vectors.csv'

rows = []
with open(CSV, newline='', encoding='utf-8') as f:
    for r in csv.DictReader(f):
        rows.append((r['mnemonic'], re.sub(r'\+(?=\d)', '', r['assembly']), int(r['encoding'], 16)))

enc_re = re.compile(r'encoding: \[([^\]]+)\]')
asm_src = '/tmp/rm-rt.s'
hex_src = '/tmp/rm-rt.hex'

def assemble(text):
    open(asm_src, 'w').write('\t' + text + '\n')
    p = subprocess.run([MC, '-triple=rm', '-show-encoding', asm_src], capture_output=True, text=True)
    m = enc_re.search(p.stdout)
    if not m: return None
    w = 0
    for i, b in enumerate(m.group(1).split(',')):
        w += int(b.strip(), 16) << (8 * i)
    return w & 0xffffffff

def disassemble(word):
    bs = [(word >> (8 * i)) & 0xff for i in range(4)]
    open(hex_src, 'w').write(' '.join('0x%02x' % b for b in bs) + '\n')
    p = subprocess.run([MC, '-triple=rm', '-disassemble', hex_src], capture_output=True, text=True)
    line = p.stdout.strip().splitlines()
    return line[0].strip() if line else None

mn_ok = rt_ok = bad = 0
problems = []
for mn, asm, exp in rows:
    w = assemble(asm)
    if w is None or w != exp:
        bad += 1; problems.append((mn, 'assemble', hex(exp), None if w is None else hex(w))); continue
    dis = disassemble(w)
    if not dis:
        bad += 1; problems.append((mn, 'disassemble-fail', hex(exp), None)); continue
    first = dis.split()[0]
    if first == mn: mn_ok += 1
    else: problems.append((mn, 'mnemonic', mn, first))
    w2 = assemble(dis)
    if w2 == w: rt_ok += 1
    else: problems.append((mn, 'roundtrip', hex(w), None if w2 is None else hex(w2)))

print('total:', len(rows), 'assemble-ok:', len(rows) - bad, 'mnemonic-ok:', mn_ok, 'roundtrip-ok:', rt_ok)
if problems:
    print('-- problems (first 20) --')
    for p in problems[:20]: print(p)
