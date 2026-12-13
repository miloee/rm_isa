/* RM 进程入口。
 *
 * 模拟器（rmsim / spike-rm 的 --syscall 模式）在 _start 时的栈布局：
 *   sp+0            argc
 *   sp+8            argv[0]
 *   ...
 *   sp+8*(argc+1)   NULL
 *   sp+8*(argc+2)   envp NULL
 * 所以直接把 sp 当 `long *` 传给 _start_c 即可（与 musl 的 RISC-V crt 一致）。
 *
 * ra = r16、sp = r18；约定第一个参数在 r21。
 */
__asm__(
".text\n"
".global " START "\n"
".type " START ",%function\n"
START ":\n"
"mv r21, r18\n"          /* arg0 = sp -> argc/argv 指针 */
"addi r18, r18, -16\n"    /* 16 字节对齐并留出调用帧 */
"jal r16, " START "_c\n"  /* 正常调用；_start_c 不返回 */
);
