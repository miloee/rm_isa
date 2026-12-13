/* RM 没有 LR/SC，也没有 CAS 指令。
 *
 * 单核模拟器下用普通 load/store 实现即可（与 LLVM 后端把 atomicrmw 之外的
 * 原子操作展开成 NotAtomic 的策略一致）。多核场景需要后续补一条 CAS。
 */

#define a_barrier a_barrier
static inline void a_barrier()
{
	__asm__ __volatile__ ("fence" : : : "memory");
}

#define a_cas a_cas
static inline int a_cas(volatile int *p, int t, int s)
{
	int old = *p;
	if (old == t) *p = s;
	return old;
}

#define a_cas_p a_cas_p
static inline void *a_cas_p(volatile void *p, void *t, void *s)
{
	void *old = *(void *volatile *)p;
	if (old == t) *(void *volatile *)p = s;
	return old;
}
