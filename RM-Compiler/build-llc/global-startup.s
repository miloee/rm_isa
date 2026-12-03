  .text
  .globl _start
_start:
  li sp, 0x80000
  li r21, 42
  bl st
  bl ld
  ecall
