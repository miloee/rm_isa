//===- RMCallingConv.td - RM Calling Conventions ----------*- tablegen -*-===//
// ADR-001：统一寄存器文件，只有一套 ABI。
// 所有标量类型（整数 / 全部标量浮点格式）都走同一组参数寄存器 r21..r28，
// 溢出的参数走栈；FP 没有专用的参数寄存器或保存区。

def CC_RM : CallingConv<[
  // 标量参数：r21..r28 依次分配（整数与浮点共用）。
  // i32 是合法类型：按 ABI 约定，i32 实参在寄存器里恒为符号扩展形态
  // （调用者负责生成该形态；返回值同理）。i8/i16 先被类型合法化提升成 i32。
  CCIfType<[i64, i32, f64, f32, f16, bf16],
           CCAssignToReg<[R21, R22, R23, R24, R25, R26, R27, R28]>>,
  // 其余参数走栈，8 字节对齐
  CCIfType<[i64, i32, f64, f32, f16, bf16], CCAssignToStack<8, 8>>
]>;

// 返回值：与参数同一组寄存器，按顺序使用 r21, r22, ...（结构体按值返回时
// 会被拆成多个标量部分依次放入）。
def RetCC_RM : CallingConv<[
  CCIfType<[i64, i32, f64, f32, f16, bf16],
           CCAssignToReg<[R21, R22, R23, R24, R25, R26, R27, R28]>>
]>;

// 被调用者保存寄存器：只有 sp(r18)。注意 ra(r16) 不是调用间保留寄存器——
// 调用指令 jal r16 会写入链接地址；每个函数在序言把自己的返回地址存栈、
// 尾声恢复（见 RMFrameLowering），因此 r16 对调用者而言是破坏寄存器。
// 被调用者保存寄存器：只有 sp(r18)。实验（CoreMark/Dhrystone 动态步数 +
// 静态指令数）表明：RM 有 64 个 GPR，寄存器压力很低，额外 callee-saved
// 寄存器带来的序言/尾声保存开销大于收益，因此保持只有 sp。
def CSR_RM : CalleeSavedRegs<(add R18)>;
