/* RM 的原子操作：ISA 有 AMO（amoadd/amoswap/amoand/amoor/amoxor/amomin/
 * amomax/…，.w/.d）和静态 CAS（cas.w/cas.d，class 0 group 4），没有 LR/SC。
 *
 * 这里把 a_cas / a_cas_p 映射到硬件 CAS 指令；musl 的 a_swap、a_fetch_add、
 * a_inc、a_dec 等在 src/internal/atomic.h 里由 a_cas 循环派生（或可直接用
 * AMO 指令，见 docs/RM-ABI-对比评审.md）。
 *
 * 注意：本文件只影响 musl 自身的锁/引用计数；编译器生成的 C11 原子操作
 * （__atomic_* / __c11_atomic_*）走 LLVM 后端，目前只有 i64 atomicrmw 用
 * AMO_D，i32 atomicrmw 与 cmpxchg 仍按 NotAtomic 展开（多核不安全，待补）。
 */

#define a_barrier a_barrier
static inline void a_barrier()
{
	__asm__ __volatile__ ("fence" : : : "memory");
}

#define a_cas a_cas
static inline int a_cas(volatile int *p, int t, int s)
{
	/* cas.w rd, rs2, (rs1)：rd = 期望值（输入）/ 旧值（输出），
	 * 若 mem[rs1] == rd 则 mem[rs1] = rs2。 */
	int old = t;
	__asm__ __volatile__ ("cas.w %0, %2, (%1)"
		: "+r"(old) : "r"(p), "r"(s) : "memory");
	return old;
}

#define a_cas_p a_cas_p
static inline void *a_cas_p(volatile void *p, void *t, void *s)
{
	void *old = t;
	__asm__ __volatile__ ("cas.d %0, %2, (%1)"
		: "+r"(old) : "r"(p), "r"(s) : "memory");
	return old;
}
