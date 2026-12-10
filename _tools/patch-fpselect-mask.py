import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    old = """    if (VT.isFloatingPoint()) {
      if (VT == MVT::f32) {
        TV = DAG.getNode(ISD::BITCAST, DL, MVT::i32, TV);
        FV = DAG.getNode(ISD::BITCAST, DL, MVT::i32, FV);
        TV = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, TV);
        FV = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, FV);
      } else {
        TV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, TV);
        FV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, FV);
      }
    }"""
    new = """    if (VT.isFloatingPoint()) {
      if (VT == MVT::f32) {
        TV = DAG.getNode(ISD::BITCAST, DL, MVT::i32, TV);
        FV = DAG.getNode(ISD::BITCAST, DL, MVT::i32, FV);
        TV = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, TV);
        FV = DAG.getNode(ISD::ZERO_EXTEND, DL, MVT::i64, FV);
      } else {
        TV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, TV);
        FV = DAG.getNode(ISD::BITCAST, DL, MVT::i64, FV);
      }
      // FP select uses a branchless bitmask sequence instead of CSEL:
      //   mask = 0 - cond ; res = FV ^ ((TV ^ FV) & mask)
      // Avoids routing FP bit patterns through the single CReg condition reg.
      SDValue Zero = DAG.getConstant(0, DL, MVT::i64);
      SDValue Mask = DAG.getNode(ISD::SUB, DL, MVT::i64, Zero, Cond);
      SDValue Xor = DAG.getNode(ISD::XOR, DL, MVT::i64, TV, FV);
      SDValue And = DAG.getNode(ISD::AND, DL, MVT::i64, Xor, Mask);
      TV = DAG.getNode(ISD::XOR, DL, MVT::i64, FV, And);
      FV = TV;
    }"""
    assert old in s, "FP select pattern not found in " + p
    s = s.replace(old, new, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("patched", p)
