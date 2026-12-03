  .text
  .globl _start
_start:
  lwu r21, 0(r18)
  addi r22, r18, 8
  bl main
  li r28, 93
  ecall
