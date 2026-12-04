#!/usr/bin/env python3
"""解析 spike --log-commits 日志，统计 RV64 动态执行指令数/分支数。"""
import re, sys

def count(path):
    total = cond = jumps = 0
    pat = re.compile(r"core\s+\d+:\s+\d+\s+0x([0-9a-f]+)\s+\(0x([0-9a-f]+)\)")
    with open(path, "r", errors="ignore") as f:
        for line in f:
            m = pat.search(line)
            if not m:
                continue
            addr = int(m.group(1), 16)
            insn = int(m.group(2), 16)
            if addr < 0x80000000:  # 跳过 spike bootrom
                continue
            total += 1
            if (insn & 3) == 3:
                opc = insn & 0x7f
                if opc == 0x63:
                    cond += 1
                elif opc in (0x6f, 0x67):
                    jumps += 1
            else:
                quad = insn & 3
                if quad == 1:
                    funct3 = (insn >> 13) & 7
                    bit12 = (insn >> 12) & 1
                    rs2 = (insn >> 2) & 0x1f
                    if funct3 == 6:
                        cond += 1
                    elif funct3 == 5 or (funct3 == 4 and rs2 == 0):
                        jumps += 1
                    elif funct3 == 1:
                        jumps += 1
    return total, cond, jumps

if __name__ == "__main__":
    for p in sys.argv[1:]:
        t, c, j = count(p)
        print("%s: instructions=%d condbr=%d jumps=%d branches=%d" % (p, t, c, j, c + j))
