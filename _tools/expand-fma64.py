import re
src, out = "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-lms.ll", "/mnt/d/dsh_workspace/_tmp/malardalen-llc/lms-no-fma64.ll"
lines = open(src, encoding="utf-8").read().split("\n")
num = 0; res = []
op = r"([^,]+)"
pat = re.compile(r"\s*(%\w+) = (?:tail )?call (?:nnan )?double @llvm\.fmuladd\.f64\(double " + op + r", double " + op + r", double " + op + r"\)(.*)")
for l in lines:
    m = pat.match(l)
    if m:
        r, a, b, c, tail = m.groups()
        tmp = "%fma_tmp_" + str(num)
        res.append("  " + tmp + " = fmul double " + a.strip() + ", " + b.strip())
        res.append("  " + r + " = fadd double " + tmp + ", " + c.strip() + tail)
        num += 1
    else:
        res.append(l)
open(out, "w", encoding="utf-8").write("\n".join(res))
print("expanded", num, "fmuladd.f64 calls")
