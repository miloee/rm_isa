import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    s = s.replace("N->getOperationName(CurDAG->getContext())", "N->getOperationName(CurDAG)")
    open(p, "w", encoding="utf-8").write(s)
    print("fixed", p)
