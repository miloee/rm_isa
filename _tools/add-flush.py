import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    old = "N->getSimpleValueType(0) << chr(92)*0"
    # simply append flush after the debug statement line
    lines = s.split(chr(10))
    out = []
    for l in lines:
        out.append(l)
        if "RM_SELECT " in l and "errs()" in l:
            out.append("  errs().flush();")
    open(p, "w", encoding="utf-8").write(chr(10).join(out))
    print("patched", p)
