  .text
  .globl _start
_start:
  lu12i r63, 0
  li sp, 0x80000
  li r21, 42
  bl st
  bl ld
  ecall
