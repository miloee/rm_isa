#!/usr/bin/env python3
"""M5：随机 C 程序差分测试（RM llc -O0/-O2 vs 原生 gcc）。

确定性随机种子生成 N 个自包含 C 程序（整数/无符号 64 位运算、rotate、除法/取余、
循环、分支、栈数组、少量浮点、函数调用），分别经 llc -O0 / -O2 编译到 RM、
在 spike-rm 上运行，与原生 gcc 的退出码比较。

用法: python3 m5-random-diff.py [N] [seed]
"""
import os, random, subprocess, sys, tempfile, pathlib

OPTS = os.environ.get("RANDOM_OPTS", "O0,O2").split(",")

N = int(sys.argv[1]) if len(sys.argv) > 1 else 20
SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 20261204
ROOT = "/mnt/d/dsh_workspace"
CLANG = "/home/milo/rvv-alt/llvm-project/build/bin/clang"
BIN = "/home/milo/rvv-alt/llvm-official/build-official/bin"
SPIKE = "/home/milo/rvv-alt/riscv-isa-sim/riscv-isa-sim/build/rm-spike"
D = pathlib.Path("/mnt/d/dsh_workspace/_tmp/random-diff")
D.mkdir(parents=True, exist_ok=True)


def gen_program(rng):
    ns = {}
    lines = []
    # 结构性覆盖：结构体传值/返回、10 参数（栈参数）、数组指针、double 混合
    lines += [
        "struct pair { unsigned long a, b; };",
        "static struct pair mkpair(unsigned long x) { struct pair p; p.a = x * 13 + 7; p.b = x ^ 0x55; return p; }",
        "static unsigned long addpairs(struct pair p, struct pair q, unsigned long k) {",
        "  return p.a + p.b * 2 + q.a * 3 + q.b * 5 + k;",
        "}",
        "static unsigned long sum10(unsigned long a, unsigned long b, unsigned long c, unsigned long d,",
        "                           unsigned long e, unsigned long f, unsigned long g, unsigned long h,",
        "                           unsigned long i, unsigned long j) {",
        "  return a + 2*b + 3*c + 4*d + 5*e + 6*f + 7*g + 8*h + 9*i + 10*j;",
        "}",
        "static unsigned long parr(const unsigned long *p, int n) {",
        "  unsigned long s = 0; int q; for (q = 0; q < n; q++) s += p[q] * (unsigned long)(q + 1); return s;",
        "}",
    ]
    # 工具函数
    lines.append("static unsigned long rotl(unsigned long x, int n) {")
    lines.append("  unsigned long r = x; int i;")
    lines.append("  for (i = 0; i < n; i++) r = (r << 1) | (r >> 63);")
    lines.append("  return r;")
    lines.append("}")
    nfunc = rng.randint(2, 4)
    for f in range(nfunc):
        args = 2
        decl = "unsigned long a0, unsigned long a1"
        terms = []
        for j in range(args):
            terms.append(rng.choice(["(a%d * %d)" % (j, rng.randint(1, 97)),
                                     "(a%d + %d)" % (j, rng.randint(0, 500)),
                                     "(a%d ^ %d)" % (j, rng.randint(0, 255))]))
        body = " + ".join(terms)
        lines.append("static unsigned long f%d(%s) {" % (f, decl))
        lines.append("  unsigned long r = %s;" % body)
        if rng.random() < 0.6:
            lines.append("  r = rotl(r, %d);" % rng.randint(1, 31))
        if rng.random() < 0.5:
            lines.append("  r = r / %d + r %% %d;" % (rng.randint(2, 31), rng.randint(2, 31)))
        lines.append("  return r;")
        lines.append("}")
    lines.append("int main(void) {")
    lines.append("  unsigned long h = %dUL;" % rng.randint(0, 0xFFFF))
    asize = rng.randint(4, 16)
    lines.append("  int i, n = %d;" % rng.randint(1, 40))
    lines.append("  unsigned long arr[%d] = {0};" % asize)
    lines.append("  for (i = 0; i < n; i++) {")
    lines.append("    h = h * %dUL + %dUL;" % (rng.randint(3, 127), rng.randint(1, 500)))
    lines.append("    if (h & %d) h = rotl(h, %d);" % (1 << rng.randint(0, 7), rng.randint(1, 15)))
    lines.append("    else h = h ^ %dUL;" % rng.randint(1, 0xFFFF))
    fcall = "f%d(h + i, %dUL)" % (rng.randint(0, nfunc - 1), rng.randint(1, 100))
    if rng.random() < 0.5:
        lines.append("    arr[i %% %d] = %s;" % (asize, fcall))
    else:
        lines.append("    arr[i %% %d] = h;" % asize)
    lines.append("  }")
    if rng.random() < 0.6:
        lines.append("  { double d = 0.0; for (i = 0; i < 5; i++) d += (double)(h & 0xffff) * 1.5 + i; h += (unsigned long)d; }")
    if rng.random() < 0.5:
        lines.append("  { unsigned long s = 0; int m = 0; while (m < n) { s += arr[m %% %d]; m += 2; } h ^= s; }" % asize)
    lines.append("  { struct pair p = mkpair(h), q = mkpair(h + %dUL); h += addpairs(p, q, %dUL); }" % (rng.randint(1, 500), rng.randint(1, 100)))
    lines.append("  h ^= sum10(h, %dUL, %dUL, %dUL, %dUL, %dUL, %dUL, %dUL, %dUL, %dUL);" % tuple(rng.randint(0, 999) for _ in range(9)))
    lines.append("  h += parr(arr, %d);" % rng.randint(2, min(6, asize)))
    if rng.random() < 0.7:
        lines.append("  { double d2 = %d.25; int k; for (k = 0; k < 7; k++) { d2 = d2 * 1.5 + (double)(h & 0xff) - (double)k; if (d2 > 1000.0) d2 = d2 / 3.0; } h += (unsigned long)(d2 / 2.0); }" % rng.randint(1, 9))
    lines.append("  h ^= (unsigned long)n * %dUL;" % rng.randint(1, 1000))
    lines.append("  return (int)(h & 0x7f);")
    lines.append("}")
    return "\n".join(lines) + "\n"


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


# 生成一次 start.o
(D / "start.s").write_text('.text\n.globl _start\n_start:\n  lu12i r63, 0\n  li sp, 0x80000\n  bl main\n  ecall\n\n.globl memset\nmemset:\n  mv r1, r21\n  mv r2, r22\n  mv r3, r23\nLms_loop:\n  beq r3, r63, Lms_done\n  sb r2, 0(r1)\n  addi r1, r1, 1\n  addi r3, r3, -1\n  jal r0, Lms_loop\nLms_done:\n  jalr r0, r16, 0\n.globl memcpy\nmemcpy:\n  mv r1, r21\n  mv r2, r22\n  mv r3, r23\nLmc_loop:\n  beq r3, r63, Lmc_done\n  lb r4, 0(r2)\n  sb r4, 0(r1)\n  addi r1, r1, 1\n  addi r2, r2, 1\n  addi r3, r3, -1\n  jal r0, Lmc_loop\nLmc_done:\n  jalr r0, r16, 0\n.globl memmove\nmemmove:\n  mv r1, r21\n  mv r2, r22\n  mv r3, r23\n  beq r3, r63, Lmm_done\n  blt r2, r1, Lmm_fwd\n  add r1, r1, r3\n  add r2, r2, r3\nLmm_back:\n  addi r1, r1, -1\n  addi r2, r2, -1\n  lb r4, 0(r2)\n  sb r4, 0(r1)\n  addi r3, r3, -1\n  beq r3, r63, Lmm_done\n  jal r0, Lmm_back\nLmm_fwd:\n  lb r4, 0(r2)\n  sb r4, 0(r1)\n  addi r1, r1, 1\n  addi r2, r2, 1\n  addi r3, r3, -1\n  beq r3, r63, Lmm_done\n  jal r0, Lmm_fwd\nLmm_done:\n  jalr r0, r16, 0\n')
run([BIN + "/llvm-mc", "-triple=rm", "-filetype=obj", str(D / "start.s"), "-o", str(D / "start.o")])

rng = random.Random(SEED)
npass = nfail = nskip = 0
for idx in range(N):
    src = D / ("rand%03d.c" % idx)
    src.write_text(gen_program(rng))
    # native
    nat = D / ("rand%03d.native" % idx)
    r = run(["gcc", "-O1", "-w", str(src), "-o", str(nat)])
    if r.returncode != 0:
        nskip += 1
        continue
    nat_rc = subprocess.run([str(nat)]).returncode & 0xff
    ok = True
    detail = []
    for ol in OPTS:
        ll = D / ("rand%03d.%s.ll" % (idx, ol))
        obj = D / ("rand%03d.%s.o" % (idx, ol))
        elf = D / ("rand%03d.%s.elf" % (idx, ol))
        r = run([CLANG, "-" + ol, "-fno-builtin", "-S", "-emit-llvm", str(src), "-o", str(ll)])
        if r.returncode != 0:
            ok = False; detail.append("clang " + ol); continue
        r = run([BIN + "/llc", "-mtriple=rm", "-" + ol, "-filetype=obj", str(ll), "-o", str(obj)])
        if r.returncode != 0:
            ok = False; detail.append("llc " + ol + ": " + (r.stderr.strip().splitlines() or [""])[-1][:120]); continue
        r = run([BIN + "/ld.lld", "-m", "elf64rm", "-e", "_start", "-o", str(elf), str(D / "start.o"), str(obj)])
        if r.returncode != 0:
            ok = False; detail.append("lld " + ol); continue
        out = run([SPIKE, str(elf), "--max-steps", "5000000", "--stats", "--dump-regs"])
        m = None
        for line in out.stderr.splitlines():
            for tok in line.split():
                if tok.startswith("r21=0x"):
                    m = int(tok[6:], 16) & 0xff
                if tok.startswith("exit="):
                    # 模拟器统计行的 exit 就是程序退出码（ecall 停机）
                    m = int(tok[5:]) & 0xff
            if "steps=" in line and "traps=" not in line and "exit=" not in line:
                pass
        if m is None:
            ok = False; detail.append("run " + ol + " (no exit)")
        elif m != nat_rc:
            ok = False; detail.append("%s rm=%d native=%d" % (ol, m, nat_rc))
    if ok:
        npass += 1
    else:
        nfail += 1
        print("FAIL rand%03d: %s" % (idx, "; ".join(detail)))

print("==== random diff: PASS=%d FAIL=%d SKIP=%d (N=%d seed=%d) ====" % (npass, nfail, nskip, N, SEED))
sys.exit(0 if nfail == 0 else 1)
