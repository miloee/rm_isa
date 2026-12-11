#!/usr/bin/env python3
"""嵌入式套件的 RM / RV64GC / AArch64 三路静态对比。

模块来源：各套件 driver 脚本已经编译好的通用 IR（clang -O2 -emit-llvm），
排除 runner（驱动桩，三路相同，计进去只会稀释差异）。
"""
import glob, os, re, subprocess, sys

BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin"
ABIN = "/home/milo/rvv-alt/llvm-official/build-aarch64/bin"
ROOT = "/mnt/d/dsh_workspace"
OUT = ROOT + "/_tmp/cmp-emb2"
os.makedirs(OUT, exist_ok=True)

RM_COND = {"beq", "bne", "blt", "bge", "bltu", "bgeu"}
RM_UNCOND = {"jal", "jalr", "b", "j"}
A64_COND = re.compile(r"^(b\.(eq|ne|lt|gt|le|ge|hi|ls|hs|lo|cs|cc|mi|pl|vs|vc)|cbz|cbnz|tbz|tbnz)$")
A64_UNCOND = {"b", "br", "ret", "bl", "blr"}
RV_COND = re.compile(r"^(c\.)?(beqz|bnez|blez|bgez|bltz|bgtz|beq|bne|blt|bge|bltu|bgeu|bgt|ble|bgtu|bleu)$")
RV_UNCOND = {"j", "jal", "jr", "jalr", "ret", "call", "tail", "c.j", "c.jr", "c.jalr", "c.jal"}


def disasm(obj, is_a64):
    od = os.path.join(ABIN if is_a64 else BIN, "llvm-objdump")
    p = subprocess.run([od, "-d", "--no-show-raw-insn", obj],
                       capture_output=True, text=True)
    ins = []
    for ln in p.stdout.splitlines():
        m = re.match(r"^\s*[0-9a-f]+:\s*(\S.*)$", ln)
        if not m:
            continue
        t = m.group(1).split("#")[0].strip()
        if not t:
            continue
        mn = t.split()[0].rstrip(",")
        if mn.startswith("."):
            continue
        ins.append(mn)
    return ins


def build(rel, triple, extra, llc, tag):
    o = os.path.join(OUT, tag + ".o")
    cmd = [llc, "-mtriple=" + triple, "-O2", "-filetype=obj", rel, "-o", o]
    if extra:
        cmd[3:3] = ["-mattr=" + extra]
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        return None
    return o


def classify(mns, arch):
    cond = uncond = 0
    for mn in mns:
        if arch == "rm":
            if mn in RM_COND or mn.startswith("bt"):
                cond += 1
            if mn in RM_UNCOND:
                uncond += 1
        elif arch == "rv":
            if RV_COND.match(mn):
                cond += 1
            if mn in RV_UNCOND:
                uncond += 1
        else:
            if A64_COND.match(mn):
                cond += 1
            if mn in A64_UNCOND:
                uncond += 1
    return len(mns), cond, uncond


def collect(patterns, exclude_pat=r"runner"):
    out = []
    for pat in patterns:
        for f in sorted(glob.glob(os.path.join(ROOT, pat))):
            b = os.path.basename(f)
            if re.search(exclude_pat, b):
                continue
            out.append(f)
    return out


SUITES = [
    ("Malardalen", collect(["_tmp/malardalen-llc/*-*.ll"])),
    ("TACLe", collect(["_tmp/tacle-llc/*-*.ll"])),
    ("BEEBS", collect(["_tmp/beebs-llc/*-*.ll"],
                      exclude_pat=r"runner|beebsc|board")),
]

grand = {"rm": [0, 0, 0], "rv": [0, 0, 0], "a64": [0, 0, 0]}
print("=" * 96)
print("嵌入式套件三路对比（同 IR，-O2，排除驱动桩）")
print("%-14s %6s %10s %10s %10s" % ("suite", "mods", "RM instr", "RV64GC", "AArch64"))
for suite, files in SUITES:
    tot = {"rm": [0, 0, 0], "rv": [0, 0, 0], "a64": [0, 0, 0]}
    nmod = 0
    for f in files:
        row = {}
        ok = True
        for arch, triple, extra, llc in (
                ("rm", "rm", "", os.path.join(BIN, "llc")),
                ("rv", "riscv64", "+m,+a,+f,+d,+c", os.path.join(BIN, "llc")),
                ("a64", "aarch64", "", os.path.join(ABIN, "llc"))):
            tag = arch + "_" + suite + "_" + os.path.basename(f).replace(".ll", "")
            o = build(f, triple, extra, llc, tag)
            if not o:
                ok = False
                break
            row[arch] = classify(disasm(o, arch == "a64"), arch)
        if not ok:
            continue
        nmod += 1
        for k in tot:
            for i in range(3):
                tot[k][i] += row[k][i]
    if nmod == 0:
        print("%-14s %6d  (no comparable modules)" % (suite, 0))
        continue
    print("%-14s %6d %10d %10d %10d" % (
        suite, nmod, tot["rm"][0], tot["rv"][0], tot["a64"][0]))
    for k in grand:
        for i in range(3):
            grand[k][i] += tot[k][i]

print()
print("=" * 96)
print("嵌入式套件汇总（Malardalen + TACLe + BEEBS）")
print("%-10s %8s %8s %8s" % ("arch", "instr", "condbr", "jumps"))
for k, label in (("rm", "RM"), ("rv", "RV64GC"), ("a64", "AArch64")):
    i, c, j = grand[k]
    print("%-10s %8d %8d %8d" % (label, i, c, j))
ri, rc, rj = grand["rm"]
vi, vc, vj = grand["rv"]
ai, ac, aj = grand["a64"]
print()
print("RM vs RV64GC : instr %+d (%+.1f%%), condbr %+d, jumps %+d"
      % (ri - vi, (ri - vi) / vi * 100, rc - vc, rj - vj))
print("RM vs AArch64: instr %+d (%+.1f%%), condbr %+d, jumps %+d"
      % (ri - ai, (ri - ai) / ai * 100, rc - ac, rj - aj))
