#!/usr/bin/env python3
"""Verify a linked RM ELF executable (used by check-link-v13.sh).

Usage:
  python3 check-linked-elf.py <readobj.txt> <text.bin> [<prog.elf>]

readobj.txt is `llvm-readobj --file-header --program-headers --sections
--symbols prog.elf` output; text.bin is the .text section contents dumped by
llvm-objcopy.

Checks:
  * ELF64 little-endian ET_EXEC with e_machine = EM_RM (0xCD52), e_flags = 0x301
  * entry == _start, and a PT_LOAD (executable) covers it
  * no .rela.* sections remain
  * every auipc+addi (PC-relative, 8 bytes) / lu12i+2xaddi (absolute, 12 bytes)
  address materialisation decodes to the symbol
    table value of one of _stack_top / _out / _value / value  (the lo==2047
    case is encoded as "addi 1023; bseti rd, rd, 10")
  * a JAL points at helper (llc-generated object code linked in)

Prints (for the shell driver):
  LOWEST 0x...    lowest PROGBITS section address (flat image base)
  ENTRY  0x...
  OUTADDR 0x...
Exit status 0 iff all checks passed.
"""
import re
import sys

EM_RM = 0xCD52
EF_EXPECTED = 0x301
readobj, textbin = sys.argv[1], sys.argv[2]

fail = []


def bad(msg):
    fail.append(msg)
    print("FAIL: " + msg)


text = open(readobj, encoding="utf-8", errors="replace").read()


def field(pat, text=text):
    m = re.search(pat, text, re.M)
    return m.group(1) if m else None


# --- ELF header ------------------------------------------------------------
cls = field(r"^\s*Class:\s+(\S+)")
data = field(r"^\s*DataEncoding:\s+(\S+)")
etype = field(r"^\s*Type:\s+(\S+)")
machine = field(r"^\s*Machine:\s+0x([0-9A-Fa-f]+)")
entry = int(field(r"^\s*Entry:\s+0x([0-9A-Fa-f]+)") or "0", 16)
if cls != "64-bit":
    bad("ELF class is %r, expected 64-bit" % cls)
if data != "LittleEndian":
    bad("data encoding is %r, expected LittleEndian" % data)
if machine is None or int(machine, 16) != EM_RM:
    bad("e_machine is 0x%s, expected EM_RM 0x%X" % (machine, EM_RM))
if etype != "Executable":
    bad("ELF type is %r, expected Executable" % etype)
eflags = field(r"^\s*Flags \[ \(0x([0-9A-Fa-f]+)\)")
if eflags is None or int(eflags, 16) != EF_EXPECTED:
    bad("e_flags is %r, expected 0x%X (ABI v1 | r63=0 | hw-fp)"
        % (eflags, EF_EXPECTED))

# --- sections --------------------------------------------------------------
sections = {}
cur = None
for line in text.splitlines():
    s = line.strip()
    if s == "Section {":
        cur = {"flags": []}
    elif cur is not None:
        if s == "}":
            if "Name" in cur:
                sections[cur["Name"]] = cur
            cur = None
            continue
        m = re.match(r"^SHF_(\w+) \(0x", s)
        if m:
            cur["flags"].append(m.group(1))
        for key, pat in (("Name", r"^Name:\s+(\S+)"),
                         ("Type", r"^Type:\s+(\S+)"),
                         ("Address", r"^Address:\s+0x([0-9A-Fa-f]+)"),
                         ("Size", r"^Size:\s+(0x[0-9A-Fa-f]+|\d+)")):
            m = re.match(pat, s)
            if m and key not in cur:
                cur[key] = m.group(1)
if ".text" not in sections:
    bad("no .text section")
    print("\n".join("0x%X" % 0 for _ in range(3)))
    sys.exit(1)
text_addr = int(sections[".text"]["Address"], 16)
for name in sections:
    if name.startswith(".rela"):
        bad("unresolved relocation section remains: " + name)

# --- symbols ---------------------------------------------------------------
symbols = {}
cur = None
for line in text.splitlines():
    s = line.strip()
    if s == "Symbol {":
        cur = {}
    elif cur is not None:
        if s == "}":
            if "Name" in cur and "Value" in cur:
                symbols[cur["Name"]] = int(cur["Value"], 16)
            cur = None
            continue
        m = re.match(r"^Name:\s+(\S+)", s)
        if m and "Name" not in cur:
            cur["Name"] = m.group(1)
        m = re.match(r"^Value:\s+0x([0-9A-Fa-f]+)", s)
        if m and "Value" not in cur:
            cur["Value"] = m.group(1)
for need in ("_start", "helper", "_out", "_value", "_stack_top", "value", "result"):
    if need not in symbols:
        bad("missing symbol " + need)
if symbols.get("_start") != entry:
    bad("entry 0x%X != _start 0x%X" % (entry, symbols.get("_start", -1)))

# --- program headers -------------------------------------------------------
loads = []
cur = None
for line in text.splitlines():
    s = line.strip()
    if s == "ProgramHeader {":
        cur = {"flags": []}
    elif cur is not None:
        if s == "}":
            loads.append(cur)
            cur = None
            continue
        m = re.match(r"^Type:\s+(\S+)", s)
        if m:
            cur["type"] = m.group(1)
        m = re.match(r"^VirtualAddress:\s+0x([0-9A-Fa-f]+)", s)
        if m:
            cur["vaddr"] = int(m.group(1), 16)
        m = re.match(r"^MemSize:\s+(\d+)", s)
        if m:
            cur["memsz"] = int(m.group(1))
        m = re.match(r"^PF_(\w+) \(0x", s)
        if m:
            cur["flags"].append(m.group(1))
loads = [p for p in loads if p.get("type", "").startswith("PT_LOAD")]
if not loads:
    bad("no PT_LOAD program header")
else:
    cover = [p for p in loads
             if p.get("vaddr", 1 << 62) <= entry < p.get("vaddr", 0) + p.get("memsz", 0)]
    if not cover:
        bad("entry 0x%X not covered by any PT_LOAD" % entry)
    if not any("X" in p.get("flags", []) for p in loads):
        bad("no executable PT_LOAD")

# --- decode .text ----------------------------------------------------------
raw = open(textbin, "rb").read()
words = []
for i in range(0, len(raw) - 3, 4):
    w = int.from_bytes(raw[i:i + 4], "little")
    if w & 1:
        bad("instruction at .text+0x%X has bit0=1 (not a 32-bit RM encoding)" % i)
    words.append((text_addr + i, w))


def sext(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


def cls(w):
    return (w >> 1) & 7


def rd(w):
    return (w >> 26) & 63


def rs1(w):
    return (w >> 20) & 63


def is_auipc(w):
    return cls(w) == 4 and ((w >> 25) & 1) == 1 and ((w >> 22) & 7) == 1


def is_lu12i(w):
    return cls(w) == 4 and ((w >> 25) & 1) == 1 and ((w >> 22) & 7) == 0


def is_addi(w):
    return cls(w) == 2 and ((w >> 19) & 1) == 0 and ((w >> 15) & 0xF) == 0


def is_bseti(w):
    # class 0 (R3 group), funct8 = 0x36: rd |= 1 << imm6
    return cls(w) == 0 and ((w >> 6) & 0xFF) == 0x36


def bseti_bit(w):
    return (w >> 14) & 0x3F


def is_jal(w):
    return cls(w) == 6 and ((w >> 25) & 1) == 0


want_addr = {symbols[n] for n in ("_stack_top", "_out", "_value", "value", "result")}
found_addr = set()
# PC-relative（auipc）地址物化是两条：auipc 移位 11 + 一条 11 位 addi。
# 绝对（lu12i）地址物化仍是三条：lu12i 移位 12 + 两条 11 位 addi。
i = 0
while i < len(words) - 1:
    a0, w0 = words[i]
    d = rd(w0)
    if is_auipc(w0):
        w1 = words[i + 1][1]
        if is_addi(w1) and rd(w1) == d and rs1(w1) == d:
            hi = sext((w0 >> 4) & 0x3FFFF, 18)
            lo = sext((w1 >> 4) & 0x7FF, 11)
            found_addr.add(a0 + (hi << 11) + lo)
            i += 2
            continue
    elif is_lu12i(w0) and i + 2 < len(words):
        w1, w2 = words[i + 1][1], words[i + 2][1]
        if is_addi(w1) and rd(w1) == d and rs1(w1) == d:
            hi = sext((w0 >> 4) & 0x3FFFF, 18)
            lo = sext((w1 >> 4) & 0x7FF, 11)
            if is_addi(w2) and rd(w2) == d and rs1(w2) == d:
                lo += sext((w2 >> 4) & 0x7FF, 11)
            elif is_bseti(w2) and rd(w2) == d and rs1(w2) == d and bseti_bit(w2) == 10:
                lo += (1 << 10)
            else:
                i += 1
                continue
            found_addr.add((hi << 12) + lo)
            i += 3
            continue
    i += 1
for a in sorted(want_addr):
    if a not in found_addr:
        bad("no patched address materialisation for 0x%X (found %s)"
            % (a, ", ".join("0x%X" % x for x in sorted(found_addr))))
if not found_addr:
    bad("no address materialisation sequences found in .text")

jal_targets = set()
for a, w in words:
    if is_jal(w):
        jal_targets.add(a + (sext((w >> 4) & 0x1FFFFF, 21) << 2))
if symbols.get("helper") not in jal_targets:
    bad("no JAL targets helper (targets: %s)"
        % ", ".join("0x%X" % x for x in sorted(jal_targets)))

lowest = min(int(s["Address"], 16) for s in sections.values()
             if s.get("Type") == "SHT_PROGBITS"
             and "ALLOC" in s.get("flags", [])
             and int(s.get("Size", "0"), 0))
print("linked ELF: machine=0x%X entry=0x%X .text@0x%X words=%d"
      % (int(machine, 16) if machine else -1, entry, text_addr, len(words)))
print("address materialisations: " +
      ", ".join("0x%X" % a for a in sorted(found_addr)))
print("relative calls: " + ", ".join("0x%X" % x for x in sorted(jal_targets)))
print("LOWEST 0x%X" % lowest)
print("ENTRY 0x%X" % entry)
print("OUTADDR 0x%X" % symbols.get("_out", 0))
sys.exit(1 if fail else 0)