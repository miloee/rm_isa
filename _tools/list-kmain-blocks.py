import re
src = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll"
lines = open(src, encoding="utf-8").read().split("\n")
start = next(i for i,l in enumerate(lines) if l.startswith("define ") and "@kmain(" in l)
depth = 0
for i in range(start, len(lines)):
    l = lines[i]
    if re.match(r"^[A-Za-z0-9_.]+:\s*(;|$)", l):
        print(i+1, l.strip())
    depth += l.count("{") - l.count("}")
    if depth == 0 and "}" in l:
        break
