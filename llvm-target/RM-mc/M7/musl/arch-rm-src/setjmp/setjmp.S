/* RM setjmp：保存 callee-saved + sp + ra。
 * RM callee-saved：r8-r14、r19、r29-r36；ra=r16、sp=r18。
 * __jmp_buf 是 32 个 ulong（256 字节），这里用了前 18 个（0..136）。
 * 参数 r21 = jmp_buf*，返回 r21 = 0。
 */
.global __setjmp
.global _setjmp
.global setjmp
.type __setjmp, %function
.type _setjmp,  %function
.type setjmp,   %function
__setjmp:
_setjmp:
setjmp:
  sd r8,    0(r21)
  sd r9,    8(r21)
  sd r10,  16(r21)
  sd r11,  24(r21)
  sd r12,  32(r21)
  sd r13,  40(r21)
  sd r14,  48(r21)
  sd r19,  56(r21)
  sd r29,  64(r21)
  sd r30,  72(r21)
  sd r31,  80(r21)
  sd r32,  88(r21)
  sd r33,  96(r21)
  sd r34, 104(r21)
  sd r35, 112(r21)
  sd r36, 120(r21)
  sd r18, 128(r21)
  sd r16, 136(r21)
  li r21, 0
  jr r16
