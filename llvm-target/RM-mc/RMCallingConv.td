//===- RMCallingConv.td - RM Calling Conventions ----------*- tablegen -*-===//
// ADR-001：统一寄存器文件，只有一套 ABI。
// 所有标量类型（整数 / 全部标量浮点格式）都走同一组参数寄存器 r21..r28，
// 溢出的参数走栈；FP 没有专用的参数寄存器或保存区。

def CC_RM : CallingConv<[
  // 标量参数：r21..r28 依次分配（整数与浮点共用）
  CCIfType<[i64, f64, f32, f16, bf16],
           CCAssignToReg<[R21, R22, R23, R24, R25, R26, R27, R28]>>,
  // 其余参数走栈，8 字节对齐
  CCIfType<[i64, f64, f32, f16, bf16], CCAssignToStack<8, 8>>
]>;

// 被调用者保存寄存器：ra(r16)、sp(r18)；浮点没有单独的保存集合
def CSR_RM : CalleeSavedRegs<(add R16, R18)>;
