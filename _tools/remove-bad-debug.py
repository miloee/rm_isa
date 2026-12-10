import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    bad = "  errs() << " + chr(34) + chr(10) + "RM_SELECT_NODE" + chr(10) + chr(34) + ";" + chr(10)
    print(p, "has bad:", bad in s)
    s = s.replace(bad, "", 1)
    open(p, "w", encoding="utf-8").write(s)
