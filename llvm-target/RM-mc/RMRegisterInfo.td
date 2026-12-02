//===- RMRegisterInfo.td - RM Registers --------------------*- tablegen -*-===//

class RMReg<bits<6> num, string n> : Register<n> {
  let Namespace = "RM";
  let HWEncoding = num;
}

let Namespace = "RM" in {
  foreach i = 0-63 in {
    def R#i : RMReg<i, "r"#i>;
    def F#i : RMReg<i, "f"#i>;
  }
  foreach i = 0-15 in {
    def C#i : RMReg<i, "c"#i>;
  }
}

def GPR : RegisterClass<"RM", [i64], 64, (sequence "R%u", 0, 63)>;
def FPR : RegisterClass<"RM", [f64], 64, (sequence "F%u", 0, 63)>;
def CReg : RegisterClass<"RM", [i1], 16, (sequence "C%u", 0, 15)>;
