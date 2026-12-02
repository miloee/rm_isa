
.text
.globl _start
_start:
  la    r21, msg
  lbu   r22, 0(r21)
  li    r23, 65
  beq   r22, r23, ok
  li    r21, 1
  b     done
ok:
  li    r21, 0
done:
  sd    r21, 0(r0)
  ecall
.data
msg:
  .asciz "A hello"
