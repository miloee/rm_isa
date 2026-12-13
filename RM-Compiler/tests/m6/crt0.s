  .text
  .globl _start
_start:
  lu12i r63, 0
  li sp, 0x80000
  bl main
  li r28, 93
  ecall
