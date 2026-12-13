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

// ABI 别名（与 RM ABI v1 一致：ra=r16, tp=r17, sp=r18）
def SP : RMReg<18, "sp">, DwarfRegAlias<R18>;
def RA : RMReg<16, "ra">, DwarfRegAlias<R16>;
def TP : RMReg<17, "tp">, DwarfRegAlias<R17>;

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
// 条件寄存器类：ISA 的 csel/cmov/cseli 只有 4 位条件字段，只能引用 r0-r15。
// 这里必须是**规范寄存器** R0..R15（c0-c15 只是同一物理寄存器的汇编别名）。
// 早先用 C0..C15 别名做寄存器类是个陷阱：别名与 R#N 是不同的寄存器 ID，
// 寄存器分配器会把它们当成两个不同的寄存器，分配到 C3 的值与 R3 互不可见。
// 改成规范寄存器后，条件值可以被分配到任意 r0-r15，多个条件可以同时存活，
// 不再需要 RMCSelCondFold 那个"把比较结果硬塞进 r15"的补丁。
def CReg : RegisterClass<"RM", [i1], 16, (sequence "R%u", 0, 15)>;
