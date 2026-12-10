import sys
src, fn, out = sys.argv[1], sys.argv[2], sys.argv[3]
lines = open(src, encoding="utf-8").read().split("\n")
start = None
for i, l in enumerate(lines):
    if l.startswith("define ") and ("@" + fn + "(") in l:
        start = i; break
assert start is not None, fn
depth = 0; end = None
for i in range(start, len(lines)):
    depth += lines[i].count("{") - lines[i].count("}")
    if depth == 0 and "}" in lines[i]:
        end = i; break
assert end is not None
first_def = next(i for i,l in enumerate(lines) if l.startswith("define "))
header = [l for l in lines[:first_def] if not l.startswith("define ")]
# keep all metadata / attribute-group definitions from tail
tail = [l for l in lines[end+1:] if l.startswith("!") or l.startswith("attributes ") or l.startswith(";") or l.startswith("...")]
body = lines[start:end+1]
open(out, "w", encoding="utf-8").write("\n".join(header + body + tail) + "\n")
print("extracted", fn, "body", len(body), "tail", len(tail))
