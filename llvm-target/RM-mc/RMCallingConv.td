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

// 被调用者保存寄存器：sp(r18) + 8 个通用寄存器。
// 注意 ra(r16) 不是调用间保留寄存器——调用指令 jal r16 会写入链接地址；
// 每个函数在序言把自己的返回地址存栈、尾声恢复（见 RMFrameLowering），
// 因此 r16 对调用者而言是破坏寄存器。
//
// 为什么需要 callee-saved 通用寄存器（2026-12-05，Dhrystone 追赶轮）：
// 旧版只有 sp，于是"跨函数调用的活值"只能溢出到栈。Dhrystone main 的热循环
// 每轮 10 次调用，循环里 ~10 个跨调用活值（合并全局基址、字符串地址、链表
// 指针、循环计数……）每次都 sd/ld 一遍 —— 动态分析显示 main 每轮 73 条访存
// 而 RV64GC 只有 43 条，多出的 30 条几乎全是这种溢出流量。RISC-V 用 s0-s11
// 12 个 callee-saved 寄存器把它全留在寄存器里。
// 早先"加了 callee-saved 反而更慢"的实验是在 MachineLICM 被副作用标记锁死、
// 地址物化仍每轮重复 4 条的时候做的；现在地址物化已能提升到 preheader，
// callee-saved 才是让提升结果"活过调用"的必要条件。
//
// 选 r8-r14 + r19：避开 r15(csel 条件寄存器)、r16(ra)、r18(sp)、r63(零寄存器)、
// r21-r28(参数/返回寄存器)，以及 r53（序言/尾声 adjustSP 的 scratch）。
def CSR_RM : CalleeSavedRegs<(add R18, (sequence "R%u", 8, 14), R19,
                                (sequence "R%u", 29, 32))>;
