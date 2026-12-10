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
    // MaterializeConst emits integer ALU nodes (LU12I/ADDI/...); their result
    // type must be an integer. Materialize the FP bit pattern as i32 (f32) or
    // i64 (f64), then emit an MV machine node to reinterpret it as VT.
    APInt Bits = C->getValueAPF().bitcastToAPInt();
    MVT IVT = (VT == MVT::f32) ? MVT::i32 : MVT::i64;
    SDValue Rd = MaterializeConst((uint64_t)Bits.getZExtValue(), IVT);
    SDValue Ops[] = {Rd};
    ReplaceNode(N, CurDAG->getMachineNode(RM::MV, DL, VT, Ops));
    return;
  }"""
    assert old in s, "old not found in " + p
    s = s.replace(old, new, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("patched", p)
