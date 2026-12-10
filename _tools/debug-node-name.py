import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
q = chr(34)
lt = chr(60)*2
nl = chr(92)+"n"
old = "  errs() " + lt + " " + q + "RM_SELECT opcode=" + q + " " + lt + " N->getOpcode() " + lt + " " + q + " vt=" + q + " " + lt + " N->getSimpleValueType(0) " + lt + " " + q + nl + q + ";"
new = "  errs() " + lt + " " + q + "RM_SELECT " + q + " " + lt + " N->getOperationName(CurDAG.getContext()) " + lt + " " + q + " vt=" + q + " " + lt + " N->getSimpleValueType(0) " + lt + " " + q + nl + q + ";"
assert old in s, "old not found"
s = s.replace(old, new, 1)
open(p, "w", encoding="utf-8").write(s)
print("changed", p)
