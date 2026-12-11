#!/usr/bin/env python3
"""RM / RV64GC / AArch64 三路静态指令数对比：CoreMark/Dhrystone/LINPACK + 嵌入式套件。

同一份 clang 通用 IR 分别用三个后端编译（RM 后端、RV64GC、AArch64），
再用 llvm-objdump 反汇编、数真实指令条数（不数伪指令/数据）。
输出每个模块的 instr/condbr/jumps，以及三路汇总。
"""
import os, re, subprocess, sys

BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin"
ABIN = "/home/milo/rvv-alt/llvm-official/build-aarch64/bin"
ROOT = "/mnt/d/dsh_workspace"
OUT = ROOT + "/_tmp/cmp-emb"
os.makedirs(OUT, exist_ok=True)

# 模块清单：(显示名, IR 路径)
MAIN = [
    ("coremark/core_main", "RM-Compiler/build-coremark/core_main.ll"),
    ("coremark/core_list_join", "RM-Compiler/build-coremark/core_list_join.ll"),
    ("coremark/core_matrix", "RM-Compiler/build-coremark/core_matrix.ll"),
    ("coremark/core_state", "RM-Compiler/build-coremark/core_state.ll"),
    ("coremark/core_util", "RM-Compiler/build-coremark/core_util.ll"),
    ("coremark/portme", "RM-Compiler/build-coremark/portme.ll"),
    ("dhrystone/dhry_pack_1", "RM-Compiler/build/dhry_pack_1.ll"),
    ("dhrystone/dhry_pack_2", "RM-Compiler/build/dhry_pack_2.ll"),
    ("linpack/linpack", "RM-Compiler/build-linpack/linpack.ll"),
]

RM_COND = {"beq", "bne", "blt", "bge", "bltu", "bgeu"}
RM_UNCOND = {"jal", "jalr", "b", "j"}
A64_COND = re.compile(r"^(b\.(eq|ne|lt|gt|le|ge|hi|ls|hs|lo|cs|cc|mi|pl|vs|vc)|cbz|cbnz|tbz|tbnz)$")
A64_UNCOND = {"b", "br", "ret", "bl", "blr", "braa", "blraa", "braaz", "blraaz"}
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
        # 跳过数据/伪指令行
        if mn.startswith("."):
            continue
        ins.append(mn)
    return ins


def build(rel, triple, extra, llc, tag):
    o = os.path.join(OUT, tag + ".o")
    cmd = [llc, "-mtriple=" + triple, "-O2", "-filetype=obj",
           os.path.join(ROOT, rel), "-o", o]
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


def run(mods, title):
    tot = {"rm": [0, 0, 0], "rv": [0, 0, 0], "a64": [0, 0, 0]}
    print("=" * 100)
    print(title)
    print("%-34s %-20s %-20s %-20s" % ("module", "RM i/c/j", "RV64GC i/c/j", "AArch64 i/c/j"))
    for name, rel in mods:
        if not os.path.exists(os.path.join(ROOT, rel)):
            continue
        row = {}
        for arch, triple, extra, llc in (
                ("rm", "rm", "", os.path.join(BIN, "llc")),
                ("rv", "riscv64", "+m,+a,+f,+d,+c", os.path.join(BIN, "llc")),
                ("a64", "aarch64", "", os.path.join(ABIN, "llc"))):
            tag = arch + "_" + name.replace("/", "_")
            o = build(rel, triple, extra, llc, tag)
            row[arch] = classify(disasm(o, arch == "a64"), arch) if o else (0, 0, 0)
            for i in range(3):
                tot[arch][i] += row[arch][i]
        print("%-34s %-20s %-20s %-20s" % (
            name,
            "%d/%d/%d" % row["rm"],
            "%d/%d/%d" % row["rv"],
            "%d/%d/%d" % row["a64"]))
    return tot


grand = {"rm": [0, 0, 0], "rv": [0, 0, 0], "a64": [0, 0, 0]}
for tot in [run(MAIN, "CoreMark / Dhrystone / LINPACK（同 IR，-O2）")]:
    for k in grand:
        for i in range(3):
            grand[k][i] += tot[k][i]

print()
print("=" * 100)
print("三路汇总（CoreMark + Dhrystone + LINPACK）")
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
print("A64 vs RV64GC: instr %+d, condbr %+d, jumps %+d"
      % (ai - vi, ac - vc, aj - vj))
