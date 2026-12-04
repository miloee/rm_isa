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
// 注意：SP/RA 是 r18/r16 的“汇编别名”，与 R18/R16 是同一物理寄存器的重复定义。
// 它们绝不能放进可分配寄存器类，否则寄存器分配器会选中别名（$sp/$ra）——这些
// 别名与 R18/R16 是不同寄存器 ID，getReservedRegs 也管不到，-O2 会把 sp 当普通
// 值写掉（t5 fib 的 sp 被 MV 覆写）。类的成员只保留唯一规范寄存器 R0..R63。
// i32 也是合法类型（i8/i16 提升到 i32）：i32 值在寄存器里恒为符号扩展形态，
// 32 位运算用 W 形式（addw/subw/.../sraw），无符号比较由选择器补零扩展。
def GPR : RegisterClass<"RM", [i64, i32, f64, f32, f16, bf16], 64,
                        (add (sequence "R%u", 0, 63))>;
def FPR : RegisterClass<"RM", [f64], 64, (sequence "F%u", 0, 63)>;
def CReg : RegisterClass<"RM", [i1], 16, (sequence "C%u", 0, 15)>;
