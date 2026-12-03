#!/usr/bin/env python3
"""RM v1.3 MC-layer acceptance: assemble every vector with llvm-mc and compare.

Reads RM-Test-Vectors-v13.csv (mnemonic,class,encoding,assembly), assembles the
assembly string verbatim with the RM target of llvm-mc (-triple=rm), and
compares the emitted 32-bit word with the CSV encoding.

Usage (from WSL):
  python3 /mnt/d/dsh_workspace/_tools/check-encodings-v13.py [csv] [llvm-mc]

Exit status: 0 iff every vector passed.
"""
import csv
import os
import subprocess
import sys
import tempfile

CSV = sys.argv[1] if len(sys.argv) > 1 else "/mnt/d/dsh_workspace/RM-Test-Vectors-v13.csv"
LLVM_MC = sys.argv[2] if len(sys.argv) > 2 else "/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-mc"
TRIPLE = "rm"


def assemble(asm, path):
    with open(path, "w", encoding="utf-8") as f:
        f.write("\t" + asm + "\n")
    proc = subprocess.run(
        [LLVM_MC, "-triple=" + TRIPLE, "-show-encoding", path],
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0:
        return None, (proc.stderr.strip() or proc.stdout.strip() or "llvm-mc failed")
    out = proc.stdout
    marker = "# encoding: ["
    idx = out.find(marker)
    if idx < 0:
        return None, "no encoding in llvm-mc output: " + out.strip()[:200]
    start = idx + len(marker)
    end = out.find("]", start)
    raw = out[start:end]
    word = 0
    for i, tok in enumerate(raw.split(",")):
        word |= int(tok.strip(), 16) << (8 * i)
    return word & 0xFFFFFFFF, ""


def main():
    rows = []
    with open(CSV, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            rows.append(row)
    if not rows:
        print("no test vectors in " + CSV)
        return 2
    expect = len(rows)
    tmpdir = tempfile.mkdtemp(prefix="rm-v13-enc-")
    path = os.path.join(tmpdir, "one.s")
    npass = 0
    failures = []
    for row in rows:
        want = int(row["encoding"], 16)
        got, err = assemble(row["assembly"], path)
        if got is None:
            failures.append((row["mnemonic"], row["assembly"], "0x%08x" % want, "ERROR: " + err))
        elif got != want:
            failures.append((row["mnemonic"], row["assembly"], "0x%08x" % want, "0x%08x" % got))
        else:
            npass += 1
    print("total: %d pass: %d mismatch: %d unsupported/error: %d"
          % (expect, npass, len(failures), 0))
    if failures:
        print("-- failures --")
        for mn, asm, want, got in failures[:50]:
            print("  %-12s %-32s want=%s got=%s" % (mn, asm, want, got))
        if len(failures) > 50:
            print("  ... %d more" % (len(failures) - 50))
        return 1
    print("ALL %d/300 VECTORS PASS" % npass if expect == 300 else "ALL %d VECTORS PASS" % npass)
    return 0


if __name__ == "__main__":
    sys.exit(main())
