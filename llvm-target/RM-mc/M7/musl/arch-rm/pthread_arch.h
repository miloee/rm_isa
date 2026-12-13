/* 线程指针 tp = r17（RM ABI v1）。
 *
 * ABI 里 tp 是**不变量**：内核/线程库维护它，编译器既不分配也不保存，
 * 调用、syscall、信号都不会破坏它（见 docs/RM-ABI-v1.md）。
 *
 * 本文件假定 tp 指向线程描述符 struct __pthread，于是
 * __pthread_self() == __get_tp()（pthread_impl.h 的 !TLS_ABOVE_TP 分支）。
 * 静态单线程程序的 tp 由 crt 在调用 __libc_start_main 之前建立。
 */

static inline uintptr_t __get_tp()
{
	uintptr_t tp;
	__asm__ __volatile__("mv %0, r17" : "=r"(tp));
	return tp;
}

#define TP_ADJ(p) (p)
#define DTP_OFFSET 0

#define MC_PC __gregs[0]
