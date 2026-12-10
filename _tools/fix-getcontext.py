import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    s = s.replace("CurDAG.getContext()", "CurDAG->getContext()")
    open(p, "w", encoding="utf-8").write(s)
    print("fixed", p)
