import sys
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    old = "\n".join([
      "    } else if (MemVT == MVT::i8) {",
      "      Opc = (LN->getExtensionType() == ISD::SEXTLOAD) ? RM::LB : RM::LBU;",
      "    } else {",
      "      break;",
      "    }"])
    new = "\n".join([
      "    } else if (MemVT == MVT::i8 || MemVT == MVT::i1) {",
      "      // i1 globals are stored as one byte (0/1); load with LBU.",
      "      Opc = (MemVT == MVT::i1 || LN->getExtensionType() != ISD::SEXTLOAD) ? RM::LBU : RM::LB;",
      "    } else {",
      "      break;",
      "    }"])
    assert old in s, "load pattern not found in " + p
    s = s.replace(old, new, 1)
    open(p, "w", encoding="utf-8").write(s)
    print("patched", p)
