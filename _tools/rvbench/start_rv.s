    .attribute arch, "rv64imafdc"
    .attribute unaligned_access, 0
    .attribute stack_align, 16
    .section .text.start,"ax",@progbits
    .globl _start
_start:
    li sp, 0x80100000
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
