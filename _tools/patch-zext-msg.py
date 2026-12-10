import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    old = "      Fail(\"zero extend shape\");"
    new = "      errs() << \"ZEXT shape SrcVT=\" << SrcVT << \" DstVT=\" << DstVT << chr(10); Fail(\"zero extend shape\");"
    # build with chr to avoid quoting issues
    new = "      errs() << \"ZEXT shape SrcVT=\" << SrcVT << \" DstVT=\" << DstVT << " + chr(34) + chr(92) + "n" + chr(34) + "; Fail(\"zero extend shape\");"
    assert old in s, "not found in " + p
    s = s.replace(old, new, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("patched", p)
