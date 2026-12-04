#!/usr/bin/env python3
"""解析 spike --log-commits 日志，统计 RV64 动态执行指令数/分支数。

为避免"HTIF 停机自旋"污染计数（RV 的 start.s 在写 tohost 之后用 1: j 1b 自旋，
而 RM 用 ecall 直接停机），可以传入 tohost 地址：计数在**第一次写 tohost 之前**
结束，两侧都只统计"真正跑完 benchmark 主体"的指令。
"""
import re
import sys

LINE_RE = re.compile(r"core\s+\d+:\s+\d+\s+0x([0-9a-f]+)\s+\(0x([0-9a-f]+)\)")


def count(path, tohost=None, skip_bootrom=True):
    total = cond = jumps = 0
    with open(path, "r", errors="ignore") as f:
        for line in f:
            m = LINE_RE.search(line)
            if not m:
                continue
            addr = int(m.group(1), 16)
            insn = int(m.group(2), 16)
            if skip_bootrom and addr < 0x80000000:
                continue
            # 停机写 tohost：这条 store 之后是自旋循环，不计入。
            if tohost is not None and " mem " in line:
                mm = re.search(r"mem\s+0x([0-9a-f]+)", line)
                if mm and int(mm.group(1), 16) == tohost:
                    break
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
    args = sys.argv[1:]
    tohost = None
    if args and args[0].startswith("--tohost="):
        tohost = int(args[0].split("=", 1)[1], 0)
        args = args[1:]
    for p in args:
        t, c, j = count(p, tohost)
        print("%s: instructions=%d condbr=%d jumps=%d branches=%d"
              % (p, t, c, j, c + j))
