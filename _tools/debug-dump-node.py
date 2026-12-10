import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    lines = s.split(chr(10))
    out = []
    q = chr(34)
    for l in lines:
        if "RM_SELECT " in l and "errs()" in l:
            out.append("  errs() " + chr(60)*2 + " " + q + chr(10) + "RM_SELECT_NODE" + chr(10) + q + ";")
        elif l.strip() == "errs().flush();":
            out.append("  N->dump();")
        else:
            out.append(l)
    open(p, "w", encoding="utf-8").write(chr(10).join(out))
    print("patched", p)
