/* RM longjmp：恢复 setjmp 保存的寄存器，返回 val（val==0 时返回 1）。
 * 参数 r21 = jmp_buf*，r22 = val。
 */
.global __longjmp
.global _longjmp
.global longjmp
.type __longjmp, %function
.type _longjmp,  %function
.type longjmp,   %function
__longjmp:
_longjmp:
longjmp:
  ld r8,    0(r21)
  ld r9,    8(r21)
  ld r10,  16(r21)
  ld r11,  24(r21)
  ld r12,  32(r21)
  ld r13,  40(r21)
  ld r14,  48(r21)
  ld r19,  56(r21)
  ld r29,  64(r21)
  ld r30,  72(r21)
  ld r31,  80(r21)
  ld r32,  88(r21)
  ld r33,  96(r21)
  ld r34, 104(r21)
  ld r35, 112(r21)
  ld r36, 120(r21)
  ld r18, 128(r21)
  ld r16, 136(r21)
  mv r21, r22
  bnez r21, .Llj_done
  li r21, 1
.Llj_done:
  jr r16
