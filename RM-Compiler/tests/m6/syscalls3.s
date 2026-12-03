  .text
  .globl rm_write
rm_write:
  li r28, 64
  ecall
  jalr r0, r16, 0

  .globl rm_read
rm_read:
  li r28, 63
  ecall
  jalr r0, r16, 0

  .globl rm_openat
rm_openat:
  li r28, 56
  ecall
  jalr r0, r16, 0

  .globl rm_close
rm_close:
  li r28, 57
  ecall
  jalr r0, r16, 0

  .globl rm_lseek
rm_lseek:
  li r28, 62
  ecall
  jalr r0, r16, 0

  .globl rm_brk
rm_brk:
  li r28, 214
  ecall
  jalr r0, r16, 0
