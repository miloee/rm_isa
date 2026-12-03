#!/usr/bin/env python3
"""RM v1.3 MC-layer round-trip acceptance.

For every vector in RM-Test-Vectors-v13.csv:
  1. assemble the assembly string with llvm-mc            -> word1
  2. check word1 == CSV encoding
  3. disassemble word1 with llvm-mc                       -> text
  4. reassemble text                                      -> word2
  5. check word2 == CSV encoding

Usage (from WSL):
  python3 /mnt/d/dsh_workspace/_tools/check-roundtrip-v13.py [csv] [llvm-mc]
"""
import csv
import os
import subprocess
import sys
import tempfile

CSV = sys.argv[1] if len(sys.argv) > 1 else "/mnt/d/dsh_workspace/RM-Test-Vectors-v13.csv"
LLVM_MC = sys.argv[2] if len(sys.argv) > 2 else "/home/milo/rvv-alt/llvm-official/build-official/bin/llvm-mc"
TRIPLE = "rm"


def _run(args, path, text):
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return subprocess.run(
        [LLVM_MC, "-triple=" + TRIPLE] + args + [path],
        capture_output=True,
        text=True,
    )


def assemble(asm, path):
    proc = _run(["-show-encoding"], path, "\t" + asm + "\n")
    if proc.returncode != 0:
        return None, (proc.stderr.strip() or "assemble failed")
    out = proc.stdout
    marker = "# encoding: ["
    idx = out.find(marker)
    if idx < 0:
        return None, "no encoding in output: " + out.strip()[:200]
    start = idx + len(marker)
    end = out.find("]", start)
    word = 0
    for i, tok in enumerate(out[start:end].split(",")):
        word |= int(tok.strip(), 16) << (8 * i)
    return word & 0xFFFFFFFF, ""


def disassemble(word, path):
    text = " ".join("0x%02x" % ((word >> (8 * i)) & 0xFF) for i in range(4)) + "\n"
    proc = _run(["-disassemble"], path, text)
    if proc.returncode != 0:
        return None, (proc.stderr.strip() or "disassemble failed")
    for line in proc.stdout.splitlines():
        line = line.split("#")[0].strip()
        if line:
            return line, ""
    return None, "empty disassembly"


def main():
    rows = []
    with open(CSV, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            rows.append(row)
    if not rows:
        print("no test vectors in " + CSV)
        return 2
    tmpdir = tempfile.mkdtemp(prefix="rm-v13-rt-")
    asm_path = os.path.join(tmpdir, "rt.s")
    dis_path = os.path.join(tmpdir, "rt.hex")
    npass = 0
    nmn = 0
    failures = []
    for row in rows:
        want = int(row["encoding"], 16)
        asm = row["assembly"]
        word, err = assemble(asm, asm_path)
        if word is None:
            failures.append((row["mnemonic"], asm, "0x%08x" % want, "assemble ERROR: " + err))
            continue
        if word != want:
            failures.append((row["mnemonic"], asm, "0x%08x" % want, "assemble got 0x%08x" % word))
            continue
        text, err = disassemble(word, dis_path)
        if text is None:
            failures.append((row["mnemonic"], asm, "0x%08x" % want, "disassemble ERROR: " + err))
            continue
        word2, err = assemble(text, asm_path)
        if word2 is None:
            failures.append((row["mnemonic"], asm, "0x%08x" % want,
                             "reassemble ERROR: %s (text %r)" % (err, text)))
            continue
        if word2 != want:
            failures.append((row["mnemonic"], asm, "0x%08x" % want,
                             "roundtrip 0x%08x (text %r)" % (word2, text)))
            continue
        # the disassembler must also recover the exact mnemonic
        if text.split()[0] != row["mnemonic"]:
            failures.append((row["mnemonic"], asm, "0x%08x" % want,
                             "disassembly prints %r" % text))
            continue
        nmn += 1
        npass += 1
    expect = len(rows)
    print("total: %d pass: %d mnemonic-exact: %d mismatch/error: %d"
          % (expect, npass, nmn, len(failures)))
    if failures:
        print("-- failures --")
        for mn, asm, want, got in failures[:50]:
            print("  %-12s %-32s want=%s %s" % (mn, asm, want, got))
        if len(failures) > 50:
            print("  ... %d more" % (len(failures) - 50))
        return 1
    print("ALL %d/%d ROUNDTRIP PASS" % (npass, expect))
    return 0


if __name__ == "__main__":
    sys.exit(main())