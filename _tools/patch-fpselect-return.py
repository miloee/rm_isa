import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    old = """      TV = DAG.getNode(ISD::XOR, DL, MVT::i64, FV, And);
      FV = TV;
    }"""
    new = """      TV = DAG.getNode(ISD::XOR, DL, MVT::i64, FV, And);
      if (VT == MVT::f32) TV = DAG.getNode(ISD::TRUNCATE, DL, MVT::i32, TV);
      return DAG.getNode(ISD::BITCAST, DL, VT, TV);
    }"""
    assert old in s, "pattern not found in " + p
    s = s.replace(old, new, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("patched", p)
