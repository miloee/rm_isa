/* 从信号处理返回：SYS_rt_sigreturn = 139 */
.global __restore
.type __restore, %function
__restore:
.global __restore_rt
.type __restore_rt, %function
__restore_rt:
  li r28, 139
  ecall
