/* RM 进程入口。
 *
 * START 是入口符号名：
 *   - crt1.o：START = "_start"，调用 _start_c(sp)；
 *   - ldso/rcrt1.o：START = "_dlstart"（或 "_start"），dlstart.c 定义了
 *     SHARED，调用 _dlstart_c(sp, &_DYNAMIC)。
 *
 * 模拟器（rmsim / spike-rm 的 --syscall 模式）在入口时的栈布局：
 *   sp+0            argc
 *   sp+8            argv[0]
 *   ...
 *   sp+8*(argc+1)   NULL
 *   sp+8*(argc+2)   envp NULL
 *   ...             envp 项 + auxv
 * 所以直接把 sp 当 `long *` 传给 _start_c 即可（与 musl 的 RISC-V crt 一致）。
 *
 * 寄存器：ra = r16、sp = r18；第一个参数 r21、第二个 r22。
 */
__asm__(
".text\n"
".global " START "\n"
".type " START ",%function\n"
START ":\n"
"lu12i r63, 0\n"         /* 软件零寄存器：入口必须清零（ABI §2；e_flags bit8） */
"mv r21, r18\n"          /* arg0 = sp -> argc/argv 指针 */
#ifdef SHARED
".weak _DYNAMIC\n"
".hidden _DYNAMIC\n"
"la r22, _DYNAMIC\n"     /* arg1 = &_DYNAMIC（_dlstart_c 用） */
#endif
"addi r18, r18, -16\n"   /* 16 字节对齐并留出调用帧 */
"jal r16, " START "_c\n" /* 正常调用；_start_c 不返回 */
);
