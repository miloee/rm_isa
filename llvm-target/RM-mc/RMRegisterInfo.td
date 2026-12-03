//===- RMRegisterInfo.td - RM Registers --------------------*- tablegen -*-===//

class RMReg<bits<16> num, string n> : Register<n> {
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

// ABI 别名（与 RM ABI 一致：ra=r16, sp=r18）
def SP : RMReg<18, "sp">;
def RA : RMReg<16, "ra">;

def GPR : RegisterClass<"RM", [i64], 64,
                        (add (sequence "R%u", 0, 63), SP, RA)>;
def FPR : RegisterClass<"RM", [f64], 64, (sequence "F%u", 0, 63)>;
def CReg : RegisterClass<"RM", [i1], 16, (sequence "C%u", 0, 15)>;
