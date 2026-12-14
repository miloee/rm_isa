/* RM 没有 SYS_vfork，用 clone 实现（与 riscv 相同）：
 * flags = CLONE_VM(0x100) | CLONE_VFORK(0x4000) | SIGCHLD(17)。
 * RM syscall：SYS_clone=220, r21=flags, r22=sp。
 */
.global vfork
.type vfork, @function
vfork:
  li r28, 220
  li r21, 0x100 | 0x4000 | 17
  mv r22, r18
  ecall
  .hidden __syscall_ret
  j __syscall_ret
