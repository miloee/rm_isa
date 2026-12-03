//===- RMCallingConv.td - RM Calling Conventions ----------*- tablegen -*-===//

def CC_RM : CallingConv<[
  // 整数参数：r21..r28 依次分配
  CCIfType<[i64], CCAssignToReg<[R21, R22, R23, R24, R25, R26, R27, R28]>>,
  // 其余参数走栈
  CCIfType<[i64], CCAssignToStack<8, 8>>
]>;

// 被调用者保存寄存器：ra(r16)、sp(r18)
def CSR_RM : CalleeSavedRegs<(add R16, R18)>;

