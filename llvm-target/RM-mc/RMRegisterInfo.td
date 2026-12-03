//===- RMRegisterInfo.td - RM Registers --------------------*- tablegen -*-===//

class RMReg<bits<16> num, string n> : Register<n> {
  let Namespace = "RM";
  let HWEncoding = num;
}

let Namespace = "RM" in {
  // DWARF: unified r0-r63 map 1:1; F#N/C#N are aliases of R#N (same physical
  // register in the unified model), sp/ra alias r18/r16.
  foreach i = 0-63 in {
    def R#i : RMReg<i, "r"#i>, DwarfRegNum<[i]>;
    def F#i : RMReg<i, "f"#i>, DwarfRegAlias<!cast<Register>("R"#i)>;
  }
  foreach i = 0-15 in {
    def C#i : RMReg<i, "c"#i>, DwarfRegAlias<!cast<Register>("R"#i)>;
  }
}

// ABI 别名（与 RM ABI 一致：ra=r16, sp=r18）
def SP : RMReg<18, "sp">, DwarfRegAlias<R18>;
def RA : RMReg<16, "ra">, DwarfRegAlias<R16>;

// ADR-001：统一寄存器类。GPR 同时承载整数与全部标量浮点类型（f64/f32/f16/bf16/fp8）。
// 编码上 FP 指令的 6 位字段与整数寄存器共用同一编号空间。
def GPR : RegisterClass<"RM", [i64, f64, f32, f16, bf16], 64,
                        (add (sequence "R%u", 0, 63), SP, RA)>;
def FPR : RegisterClass<"RM", [f64], 64, (sequence "F%u", 0, 63)>;
def CReg : RegisterClass<"RM", [i1], 16, (sequence "C%u", 0, 15)>;
