import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    old = "\n".join([
      "    if (DstVT != MVT::i64 || SrcVT != MVT::i32)",
      "      Fail(\"zero extend shape\");"])
    new = "\n".join([
      "    if (DstVT != MVT::i64 ||",
      "        (SrcVT != MVT::i32 && SrcVT != MVT::i16 && SrcVT != MVT::i8))",
      "      Fail(\"zero extend shape\");"])
    assert old in s, "shape check not found in " + p
    s = s.replace(old, new, 1)
    old2 = "    SDValue Sh = CurDAG->getTargetConstant(32, DL, MVT::i64);"
    new2 = "\n".join([
      "    // Shift amount: 64 - source width, so SLLI+SRLI zero-extends.",
      "    int64_t ShAmt = (SrcVT == MVT::i8) ? 56 : (SrcVT == MVT::i16) ? 48 : 32;",
      "    SDValue Sh = CurDAG->getTargetConstant(ShAmt, DL, MVT::i64);"])
    assert old2 in s, "shift const not found in " + p
    s = s.replace(old2, new2, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("patched", p)
