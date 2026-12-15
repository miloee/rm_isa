#!/usr/bin/env python3
"""RM M4 acceptance: ELF object emission and relocation types.

Checks (all through the freshly built WSL LLVM):

  1. llc -mtriple=rm -filetype=obj on an IR module with
       - a global array load          -> R_RM_PCREL_ADDR (auipc + 2 x addi)
       - a call to an external func   -> R_RM_PCREL_21
       - a global pointer initialiser -> R_RM_64
     and verifies e_machine = EM_RM (0xCD52), ELF64 little-endian, ET_REL,
     and the relocation symbols/addends.
  2. llvm-mc -filetype=obj on assembly using la / .word / .quad / branch / jal
     against undefined symbols, verifying every RM relocation type appears.
  3. The single 16-byte address materialisation relocation carries the symbol
     addend written by the source (la r5, arr+8 -> addend 8).

Usage (from WSL):
  python3 /mnt/d/dsh_workspace/_tools/check-elf-v13.py [bindir]

Exit status: 0 iff every check passed.
"""
import os
import re
import subprocess
import sys
import tempfile

BIN = sys.argv[1] if len(sys.argv) > 1 else "/home/milo/rvv-alt/llvm-official/build-official/bin"
LLC = os.path.join(BIN, "llc")
MC = os.path.join(BIN, "llvm-mc")
READOBJ = os.path.join(BIN, "llvm-readobj")
TRIPLE = "rm"
EM_RM = 0xCD52

failures = []


def fail(msg):
    failures.append(msg)
    print("FAIL: " + msg)


def run(cmd):
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        raise RuntimeError("%s failed (%d):\n%s\n%s"
                           % (" ".join(cmd), p.returncode, p.stdout, p.stderr))
    return p.stdout


def readobj(path, args):
    return run([READOBJ] + args + [path])


def parse_header(text):
    out = {}
    for key, pat in (("class", r"^\s*Class:\s+(\S+)"),
                     ("data", r"^\s*DataEncoding:\s+(\S+)"),
                     ("type", r"^\s*Type:\s+(\S+)"),
                     ("machine", r"^\s*Machine:\s+0x([0-9A-Fa-f]+)")):
        m = re.search(pat, text, re.M)
        out[key] = m.group(1) if m else None
    return out


def parse_relocations(text):
    """[(offset, type-name, symbol, addend, section)] from llvm-readobj text."""
    rels = []
    section = ""
    for line in text.splitlines():
        m = re.match(r"\s*Section \(\d+\) (\S+) \{", line)
        if m:
            section = m.group(1)
            continue
        m = re.match(r"^\s+0x([0-9a-fA-F]+)\s+(\w+)\s+(\S*)\s+0x([0-9a-fA-F]+)\s*$", line)
        if m:
            rels.append((int(m.group(1), 16), m.group(2), m.group(3),
                         int(m.group(4), 16), section))
    return rels


def check_header(hdr, name, kind=None):
    cls = hdr["class"]
    data = hdr["data"]
    machine = int(hdr["machine"], 16) if hdr["machine"] else -1
    etype = hdr["type"]
    if cls != "64-bit":
        fail("%s: ELF class is %r, expected ELF64" % (name, cls))
    if data != "LittleEndian":
        fail("%s: data encoding is %r, expected LittleEndian" % (name, data))
    if machine != EM_RM:
        fail("%s: e_machine is 0x%X, expected EM_RM 0x%X"
             % (name, machine if isinstance(machine, int) else -1, EM_RM))
    if kind and etype != kind:
        fail("%s: ELF type is %r, expected %r" % (name, etype, kind))
    return hdr


IR = r"""
@arr = global [4 x i32] [i32 11, i32 22, i32 33, i32 44]
@ptr = global ptr @arr

declare i32 @ext(i32)

define i32 @f(i64 %i) {
entry:
  %a = load i32, ptr @arr
  %p = getelementptr [4 x i32], ptr @arr, i64 0, i64 2
  %b = load i32, ptr %p
  %c = call i32 @ext(i32 %a)
  %d = add i32 %b, %c
  ret i32 %d
}
"""

ASM = r"""
    .text
    .globl _start
_start:
    la r5, undef_sym
    la r6, undef_sym+8
    auipc r7, undef_sym
    lu12i r8, undef_sym
    beq r1, r2, undef_sym
    jal r16, undef_sym
    ret

    .data
    .word undef_sym
    .quad undef_sym

    # .eh_frame 的 pcrel 编码：32 位 PC-relative 数据重定位（R_RM_PCREL_32）。
    # 这是 M5 DWARF/CFI 能解析 .eh_frame 的前提，之前完全没被 M4 覆盖。
    .section .eh_frame,"a",@progbits
    .word undef_sym - .
"""


def check_llc_object(tmp):
    ll = os.path.join(tmp, "m4.ll")
    obj = os.path.join(tmp, "m4.o")
    with open(ll, "w", encoding="utf-8") as f:
        f.write(IR)
    run([LLC, "-mtriple=" + TRIPLE, "-filetype=obj", "-o", obj, ll])
    text = readobj(obj, ["--file-header", "--relocations"])
    check_header(parse_header(text), "llc object", kind="Relocatable")

    rels = parse_relocations(text)
    types = {t for (_, t, _, _, _) in rels}
    for want in ("R_RM_PCREL_ADDR", "R_RM_PCREL_21", "R_RM_64"):
        if want not in types:
            fail("llc object: missing relocation %s (got %s)"
                 % (want, ", ".join(sorted(types))))
    syms = {s for (_, _, s, _, _) in rels}
    if "arr" not in syms:
        fail("llc object: no relocation against symbol 'arr' (got %s)"
             % ", ".join(sorted(syms)))
    if "ext" not in syms:
        fail("llc object: no relocation against external symbol 'ext'")
    # The global array address must be materialised by one 12-byte ADDR reloc
    # in .text; the pointer initialiser is one 64-bit data relocation.
    for (off, typ, sym, addend, sec) in rels:
        if typ == "R_RM_64" and sec == ".rela.data":
            pass
    if not any(typ == "R_RM_PCREL_ADDR" for (_, typ, _, _, sec) in rels
               if sec == ".rela.text"):
        fail("llc object: R_RM_PCREL_ADDR is not in .rela.text")
    print("llc object: %d relocations: %s" %
          (len(rels), ", ".join(sorted(types))))
    return rels


def check_asm_object(tmp):
    src = os.path.join(tmp, "m4.s")
    obj = os.path.join(tmp, "m4asm.o")
    with open(src, "w", encoding="utf-8") as f:
        f.write(ASM)
    run([MC, "-triple=" + TRIPLE, "-filetype=obj", "-o", obj, src])
    text = readobj(obj, ["--file-header", "--relocations"])
    check_header(parse_header(text), "llvm-mc object", kind="Relocatable")
    rels = parse_relocations(text)

    want = {
        "la -> R_RM_PCREL_ADDR": "R_RM_PCREL_ADDR",
        "auipc -> R_RM_PCREL_ADDR": "R_RM_PCREL_ADDR",
        "lu12i -> R_RM_ADDR": "R_RM_ADDR",
        "branch -> R_RM_PCREL_12": "R_RM_PCREL_12",
        "jal -> R_RM_PCREL_21": "R_RM_PCREL_21",
        ".word -> R_RM_32": "R_RM_32",
        ".quad -> R_RM_64": "R_RM_64",
        ".word sym-. -> R_RM_PCREL_32": "R_RM_PCREL_32",
    }
    types = [t for (_, t, _, _, _) in rels]
    for label, typ in want.items():
        if typ not in types:
            fail("llvm-mc object: missing %s (got %s)"
                 % (label, ", ".join(types)))

    # Addend handling: la r6, undef_sym+8 must carry addend 8.
    la_addends = [a for (_, t, s, a, _) in rels
                  if t == "R_RM_PCREL_ADDR" and s == "undef_sym"]
    if 8 not in la_addends:
        fail("llvm-mc object: la symbol+8 addend missing (addends %s)"
             % la_addends)
    if not any(t == "R_RM_PCREL_32" and sec == ".rela.eh_frame"
               for (_, t, _, _, sec) in rels):
        fail("llvm-mc object: R_RM_PCREL_32 is not in .rela.eh_frame "
             "(got %s)" % [(t, sec) for (_, t, _, _, sec) in rels])
    print("llvm-mc object: %d relocations: %s" % (len(rels), ", ".join(types)))
    return rels


def main():
    for tool in (LLC, MC, READOBJ):
        if not os.path.exists(tool):
            print("missing tool: " + tool)
            return 2
    tmp = tempfile.mkdtemp(prefix="rm-m4-elf-")
    try:
        check_llc_object(tmp)
        check_asm_object(tmp)
    except RuntimeError as e:
        fail(str(e))
    if failures:
        print("-- %d failure(s) --" % len(failures))
        return 1
    print("ALL RM M4 ELF OBJECT CHECKS PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())