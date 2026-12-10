import sys
src, fn, out = sys.argv[1], sys.argv[2], sys.argv[3]
all_lines = open(src, encoding="utf-8").read().split("\n")
# metadata/attributes are typically at the end; keep every line starting with ! or attributes
keep = [l for l in all_lines if l.startswith("!") or l.startswith("attributes ") or l.startswith("target ") or l.startswith("source_filename")]
start = None
for i, l in enumerate(all_lines):
    if l.startswith("define ") and ("@" + fn + "(") in l:
        start = i; break
assert start is not None, fn
depth = 0; end = None
for i in range(start, len(all_lines)):
    depth += all_lines[i].count("{") - all_lines[i].count("}")
    if depth == 0 and "}" in all_lines[i]:
        end = i; break
assert end is not None
body = all_lines[start:end+1]
# globals needed by body: keep all @global declarations from header
globs = [l for l in all_lines[:start] if l.startswith("@")]
open(out, "w", encoding="utf-8").write("\n".join(keep + globs + body) + "\n")
print("extracted", fn, "body", len(body), "keep", len(keep), "globs", len(globs))
