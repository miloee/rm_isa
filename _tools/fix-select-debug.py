import sys
p = sys.argv[1]
lines = open(p, encoding="utf-8").read().split(chr(10))
out = []
i = 0
while i < len(lines):
    l = lines[i]
    if "RM_SELECT opcode=" in l:
        i += 1
        while i < len(lines) and lines[i].strip() in [";", chr(34) + ";"]:
            i += 1
        continue
    out.append(l)
    i += 1
s = chr(10).join(out)
needle = "void RMDAGToDAGISel::Select(SDNode *N) {"
pos = s.find(needle)
assert pos >= 0
br = s.find("{", pos)
q = chr(34)
lt = chr(60) * 2
nl_lit = chr(92) + "n"
dbg = chr(10) + "  errs() " + lt + " " + q + "RM_SELECT opcode=" + q + " " + lt + " N->getOpcode() " + lt + " " + q + " vt=" + q + " " + lt + " N->getSimpleValueType(0) " + lt + " " + q + nl_lit + q + ";"
s = s[:br+1] + dbg + s[br+1:]
open(p, "w", encoding="utf-8").write(s)
print("fixed", p)
