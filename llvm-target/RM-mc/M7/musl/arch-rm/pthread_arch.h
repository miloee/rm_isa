/* 没有线程指针寄存器（ABI 里没有 tp）。
 *
 * 单线程静态链接用固定的 pthread 结构体：__get_tp() 返回它的地址，
 * 于是 __pthread_self() == __get_tp()（见 pthread_impl.h 的 !TLS_ABOVE_TP
 * 分支）。结构体本身在 src/thread/rm/tp.c 里定义，由 __init_tp 初始化。
 *
 * 这样不需要动 ABI，也不需要保留任何 callee-saved 寄存器。
 */

static inline uintptr_t __get_tp()
{
	extern pthread_t __rm_default_pthread;
	return (uintptr_t)__rm_default_pthread;
}

#define TP_ADJ(p) (p)
#define DTP_OFFSET 0

#define MC_PC __gregs[0]
