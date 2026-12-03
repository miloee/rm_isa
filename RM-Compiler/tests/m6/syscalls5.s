  .text
  .globl rm_write
rm_write:
  li r28, 64
  ecall
  jalr r0, r16, 0

  .globl rm_brk
rm_brk:
  li r28, 214
  ecall
  jalr r0, r16, 0

  .globl rm_set_tid_address
rm_set_tid_address:
  li r28, 96
  ecall
  jalr r0, r16, 0

  .globl rm_getuid
rm_getuid:
  li r28, 174
  ecall
  jalr r0, r16, 0

  .globl rm_futex
rm_futex:
  li r28, 98
  ecall
  jalr r0, r16, 0

  .globl rm_rt_sigaction
rm_rt_sigaction:
  li r28, 134
  ecall
  jalr r0, r16, 0

  .globl rm_sched_yield
rm_sched_yield:
  li r28, 124
  ecall
  jalr r0, r16, 0

  .globl rm_clock_nanosleep
rm_clock_nanosleep:
  li r28, 115
  ecall
  jalr r0, r16, 0

  .globl rm_fstat
rm_fstat:
  li r28, 80
  ecall
  jalr r0, r16, 0

  .globl rm_statx
rm_statx:
  li r28, 291
  ecall
  jalr r0, r16, 0

  .globl rm_mremap
rm_mremap:
  li r28, 216
  ecall
  jalr r0, r16, 0

