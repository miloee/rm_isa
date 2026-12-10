import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    new = """  case ISD::ConstantFP: {
    auto *C = cast<ConstantFPSDNode>(N);
    MVT VT = N->getSimpleValueType(0);
    // Integer ALU opcodes (LU12I/ADDI/SLLI) cannot carry an FP result type;
    // materialize the bit pattern as i64 then bitcast back to f32/f64.
    APInt Bits = C->getValueAPF().bitcastToAPInt();
    MVT IVT = (VT == MVT::f32) ? MVT::i32 : MVT::i64;
    SDValue Rd = MaterializeConst((uint64_t)Bits.getZExtValue(), IVT);
    ReplaceNode(N, CurDAG->getNode(ISD::BITCAST, DL, VT, Rd).getNode());
    return;
  }"""
    old = """  case ISD::ConstantFP: {
    auto *C = cast<ConstantFPSDNode>(N);
    APInt Bits = C->getValueAPF().bitcastToAPInt();
    SDValue Rd = MaterializeConst((uint64_t)Bits.getZExtValue(),
                                  N->getSimpleValueType(0));
    ReplaceNode(N, Rd.getNode());
    return;
  }"""
    assert new in s, "patched pattern not found in " + p
    s = s.replace(new, old, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("reverted", p)
