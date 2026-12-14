/* RM 可取消系统调用：__syscall_cp_asm(cancel*, nr, a1..a6)
 * 参数：r21=cancel，r22=nr，r23..r27=a1..a5，a6 在栈顶 0(sp)。
 * RM syscall：号在 r28，参数 r21..r26，ecall。
 */
.global __cp_begin
.hidden __cp_begin
.global __cp_end
.hidden __cp_end
.global __cp_cancel
.hidden __cp_cancel
.hidden __cancel
.global __syscall_cp_asm
.hidden __syscall_cp_asm
.type __syscall_cp_asm, %function
__syscall_cp_asm:
__cp_begin:
  lw r7, 0(r21)       /* *cancel */
  bnez r7, __cp_cancel
  mv r7, r22          /* nr */
  mv r21, r23
  mv r22, r24
  mv r23, r25
  mv r24, r26
  mv r25, r27
  ld r26, 0(r18)      /* 第 7 个参数在栈上 */
  mv r28, r7
  ecall
__cp_end:
  jr r16
__cp_cancel:
  j __cancel
