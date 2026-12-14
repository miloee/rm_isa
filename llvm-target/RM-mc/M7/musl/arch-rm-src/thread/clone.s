/* __clone(func, stack, flags, arg, ptid, tls, ctid)
 *   r21,  r22,  r23,  r24, r25, r26, r27
 * syscall(SYS_clone=220, flags, stack, ptid, tls, ctid)
 *   r28=220, r21..r25
 */
.global __clone
.type  __clone, %function
__clone:
  /* 把 func 和 arg 放到新栈顶 */
  addi r22, r22, -16
  sd r21, 0(r22)
  sd r24, 8(r22)

  mv r21, r23        /* flags */
  mv r23, r25        /* ptid */
  mv r24, r26        /* tls */
  mv r25, r27        /* ctid */
  li r28, 220
  ecall

  bnez r21, .Lclone_parent
  /* 子进程：栈已切到新栈 */
  ld r7, 0(r18)      /* func */
  ld r21, 8(r18)     /* arg */
  jalr r16, r7, 0    /* func(arg) */
  li r28, 93         /* SYS_exit */
  ecall
.Lclone_parent:
  jr r16
