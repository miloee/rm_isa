import re, sys
src, out = sys.argv[1], sys.argv[2]
s = open(src, encoding="utf-8").read()
pat = re.compile(r"(%\w+ = )select i1 %\w+, (\w+ [^,]+), (\w+ [^\n]+)")
def repl(m):
    return m.group(1) + m.group(3).strip()
s2, n = pat.subn(repl, s)
open(out, "w", encoding="utf-8").write(s2)
print("replaced", n)
