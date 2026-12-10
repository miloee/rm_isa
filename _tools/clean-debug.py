import sys
for p in sys.argv[1:]:
    lines = open(p, encoding="utf-8").read().split(chr(10))
    out = []
    skip = 0
    for l in lines:
        if skip > 0:
            skip -= 1
            continue
        if "RM_SELECT" in l and "errs()" in l:
            skip = 2  # skip the continuation lines and N->dump()
            continue
        if l.strip() in ["N->dump();", "errs().flush();"]:
            continue
        out.append(l)
    open(p, "w", encoding="utf-8").write(chr(10).join(out))
    print("cleaned", p)
