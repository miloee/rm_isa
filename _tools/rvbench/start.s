    .section .text.start,"ax",@progbits
    .globl _start
_start:
    li sp, 0x80100000
    // spike 复位时 mstatus.FS = 0（FP 单元关闭），此时任何浮点指令都会被判
    // 非法指令。整数基准（CoreMark/Dhrystone）不受影响，但 LINPACK 这类
    // 双精度程序会一进 main 就 trap。这里把 FS 置成 Dirty。
    li t0, 0x6000
    csrs mstatus, t0
    call main
    slli a0, a0, 1
    ori  a0, a0, 1
    la   t0, tohost
    sd   a0, 0(t0)
1:  j 1b

    .data
    .align 3
    .globl tohost
tohost: .dword 0
    .align 3
    .globl fromhost
fromhost: .dword 0
