/* sigsetjmp(env, savemask)：savemask!=0 时还要保存信号掩码。
 * 借用一个 callee-saved 寄存器（r8）跨 setjmp 调用保存 env。
 */
.global sigsetjmp
.global __sigsetjmp
.type sigsetjmp, %function
.type __sigsetjmp, %function
sigsetjmp:
__sigsetjmp:
  beqz r22, .Lsigjmp_nosave
  sd r16, 208(r21)   /* ra */
  sd r8,  224(r21)   /* callee-saved r8 */
  mv r8, r21         /* env */
  call setjmp
  mv r22, r21        /* 返回值 -> __sigsetjmp_tail 的第 2 个参数 */
  mv r21, r8         /* env */
  ld r8,  224(r21)
  ld r16, 208(r21)
  .hidden __sigsetjmp_tail
  j __sigsetjmp_tail
.Lsigjmp_nosave:
  j setjmp
