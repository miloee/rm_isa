# t_bench.s - 简单循环（性能对比用）
.text
_start:
  li    r21, 0
  li    r22, 0
  li    r23, 10000000
loop:
  add   r21, r21, r22
  addi  r22, r22, 1
  blt   r22, r23, loop
  li    r21, 0
  ecall
