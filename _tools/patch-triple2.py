#!/usr/bin/env python3
cpp = "/home/milo/rvv-alt/llvm-project/llvm/lib/TargetParser/Triple.cpp"
tdl = "/home/milo/rvv-alt/llvm-project/llvm/lib/TargetParser/TargetDataLayout.cpp"

s = open(cpp).read()
# 1) remove wrongly inserted case inside getTrampolineSize
i = s.find("unsigned Triple::getTrampolineSize() const {")
if i < 0: raise SystemExit("no getTrampolineSize")
bad = "  case Triple::rm:\n    return Triple::ELF;\n"
j = s.find(bad, i)
if j >= 0 and j - i < 200:
    s = s[:j] + s[j+len(bad):]
    print("removed bad getTrampolineSize insertion")
# 2) insert into getDefaultFormat
anchor = "static Triple::ObjectFormatType getDefaultFormat(const Triple &T) {\n  switch (T.getArch()) {\n"
if anchor in s and "case Triple::rm:\n    return Triple::ELF;\n  case Triple::UnknownArch:" not in s:
    s = s.replace(anchor, anchor + "  case Triple::rm:\n    return Triple::ELF;\n", 1)
    print("inserted getDefaultFormat rm case")
open(cpp, "w").write(s)

t = open(tdl).read()
anchor2 = "std::string Triple::computeDataLayout(StringRef ABIName) const {\n  switch (getArch()) {\n"
if anchor2 in t and "case Triple::rm:" not in t:
    t = t.replace(anchor2, anchor2 + '  case Triple::rm:\n    return "e-m:e-p:64:64-i64:64-i128:128-n32:64-S128";\n', 1)
    open(tdl, "w").write(t)
    print("patched TargetDataLayout")
else:
    print("TargetDataLayout already patched or anchor missing")
