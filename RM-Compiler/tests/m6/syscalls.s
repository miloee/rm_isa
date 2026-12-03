  .text
  .globl rm_write
rm_write:
  li r28, 64
  ecall
  jalr r0, r16, 0

  .globl rm_exit
rm_exit:
  li r28, 93
  ecall
  jalr r0, r16, 0
