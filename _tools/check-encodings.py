#!/usr/bin/env python3
import csv, re, subprocess, tempfile, sys

LLVMMC = sys.argv[1] if len(sys.argv) > 1 else '/home/milo/rvv-alt/llvm-project/build-rm/bin/llvm-mc'
CSV = sys.argv[2] if len(sys.argv) > 2 else '/mnt/d/dsh_workspace/RM-Test-Vectors.csv'

rows = []
with open(CSV, newline='', encoding='utf-8') as f:
    for r in csv.DictReader(f):
        asm = re.sub(r'\+(?=\d)', '', r['assembly'])
        rows.append((r['mnemonic'], asm, int(r['encoding'], 16)))

src = '/tmp/rm-one.s'
enc_re = re.compile(r'encoding: \[([^\]]+)\]')
pass_n = fail_n = unsupported = 0
failures = []
for mn, asm, exp in rows:
    with open(src, 'w') as f:
        f.write('\t' + asm + '\n')
    try:
        out = subprocess.run([LLVMMC, '-triple=rm', '-show-encoding', src],
                             capture_output=True, text=True, timeout=10)
    except Exception:
        unsupported += 1; continue
    m = enc_re.search(out.stdout)
    if not m:
        unsupported += 1; continue
    word = 0
    for i, b in enumerate(m.group(1).split(',')):
        word += int(b.strip(), 16) << (8 * i)
    if word & 0xffffffff == exp:
        pass_n += 1
    else:
        fail_n += 1
        failures.append((mn, asm, hex(exp), hex(word & 0xffffffff)))

print('total:', len(rows), 'pass:', pass_n, 'mismatch:', fail_n, 'unsupported/error:', unsupported)
for f in failures[:25]:
    print(f[0].ljust(12), f[1].ljust(26), 'exp=' + f[2], 'got=' + f[3])
