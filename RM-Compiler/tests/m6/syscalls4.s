  .text
  .globl rm_write
rm_write:
  li r28, 64
  ecall
  jalr r0, r16, 0

  .globl rm_mmap
rm_mmap:
  li r28, 222
  ecall
  jalr r0, r16, 0

  .globl rm_munmap
rm_munmap:
  li r28, 215
  ecall
  jalr r0, r16, 0

  .globl rm_mprotect
rm_mprotect:
  li r28, 226
  ecall
  jalr r0, r16, 0

  .globl rm_exit_group
rm_exit_group:
  li r28, 94
  ecall
  jalr r0, r16, 0

  .globl rm_clock_gettime
rm_clock_gettime:
  li r28, 113
  ecall
  jalr r0, r16, 0

  .globl rm_getrandom
rm_getrandom:
  li r28, 278
  ecall
  jalr r0, r16, 0

  .globl rm_writev
rm_writev:
  li r28, 66
  ecall
  jalr r0, r16, 0

  .globl rm_getpid
rm_getpid:
  li r28, 172
  ecall
  jalr r0, r16, 0

  .globl rm_brk
rm_brk:
  li r28, 214
  ecall
  jalr r0, r16, 0
