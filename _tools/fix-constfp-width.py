import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    old = """    SDValue Rd = MaterializeConst((uint64_t)Bits.getZExtValue(), MVT::i64);
    ReplaceNode(N, CurDAG->getNode(ISD::BITCAST, DL, VT, Rd).getNode());"""
    new = """    MVT IVT = (VT == MVT::f32) ? MVT::i32 : MVT::i64;
    SDValue Rd = MaterializeConst((uint64_t)Bits.getZExtValue(), IVT);
    ReplaceNode(N, CurDAG->getNode(ISD::BITCAST, DL, VT, Rd).getNode());"""
    assert old in s, "pattern not found in " + p
    s = s.replace(old, new, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("fixed", p)
