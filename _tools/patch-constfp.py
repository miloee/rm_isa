import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    old = """  case ISD::ConstantFP: {
    auto *C = cast<ConstantFPSDNode>(N);
    APInt Bits = C->getValueAPF().bitcastToAPInt();
    SDValue Rd = MaterializeConst((uint64_t)Bits.getZExtValue(),
                                  N->getSimpleValueType(0));
    ReplaceNode(N, Rd.getNode());
    return;
  }"""
    new = """  case ISD::ConstantFP: {
    auto *C = cast<ConstantFPSDNode>(N);
    MVT VT = N->getSimpleValueType(0);
    // Integer ALU opcodes (LU12I/ADDI/SLLI) cannot carry an FP result type;
    // materialize the bit pattern as i64 then bitcast back to f32/f64.
    APInt Bits = C->getValueAPF().bitcastToAPInt();
    SDValue Rd = MaterializeConst((uint64_t)Bits.getZExtValue(), MVT::i64);
    ReplaceNode(N, CurDAG->getNode(ISD::BITCAST, DL, VT, Rd).getNode());
    return;
  }"""
    assert old in s, "ConstantFP pattern not found in " + p
    s = s.replace(old, new, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("patched", p)
