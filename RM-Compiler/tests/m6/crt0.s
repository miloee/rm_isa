  .text
  .globl _start
_start:
  li sp, 0x80000
  bl main
  li r28, 93
  ecall
