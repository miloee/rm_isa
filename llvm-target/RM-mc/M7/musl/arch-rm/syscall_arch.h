/* RM (RISC-V MILO) syscall ABI.
 *
 * 与 Linux/RISC-V 的差别（见 docs/RM-ABI-syscall.md）：
 *   系统调用号   r28   （RISC-V 是 a7=x17）
 *   参数        r21-r26（RISC-V 是 a0-a5=x10-x15）
 *   返回值       r21
 *   指令        ecall
 *
 * 寄存器名用 clang TargetInfo 里的规范名 rNN：RM 没有 a0/a7 这类别名，
 * 只有 r0..r63 加 ra/sp/c0-c15。
 *
 * 注意约束写法必须是 "=r"(x0) + "0"(x0) 的形式：匹配约束不能指向
 * read-write ("+r") 操作数，clang 会报 invalid input constraint。
 */

#define __SYSCALL_LL_E(x) (x)
#define __SYSCALL_LL_O(x) (x)

#define __asm_syscall(...) \
	__asm__ __volatile__ ("ecall\n\t" \
	: "=r"(x0) : __VA_ARGS__ : "memory"); \
	return x0;

static inline long __syscall0(long n)
{
	register long x0 __asm__("r21");
	register long nr __asm__("r28") = n;
	__asm_syscall("r"(nr))
}

static inline long __syscall1(long n, long a)
{
	register long x0 __asm__("r21") = a;
	register long nr __asm__("r28") = n;
	__asm_syscall("r"(nr), "0"(x0))
}

static inline long __syscall2(long n, long a, long b)
{
	register long x0 __asm__("r21") = a;
	register long x1 __asm__("r22") = b;
	register long nr __asm__("r28") = n;
	__asm_syscall("r"(nr), "0"(x0), "r"(x1))
}

static inline long __syscall3(long n, long a, long b, long c)
{
	register long x0 __asm__("r21") = a;
	register long x1 __asm__("r22") = b;
	register long x2 __asm__("r23") = c;
	register long nr __asm__("r28") = n;
	__asm_syscall("r"(nr), "0"(x0), "r"(x1), "r"(x2))
}

static inline long __syscall4(long n, long a, long b, long c, long d)
{
	register long x0 __asm__("r21") = a;
	register long x1 __asm__("r22") = b;
	register long x2 __asm__("r23") = c;
	register long x3 __asm__("r24") = d;
	register long nr __asm__("r28") = n;
	__asm_syscall("r"(nr), "0"(x0), "r"(x1), "r"(x2), "r"(x3))
}

static inline long __syscall5(long n, long a, long b, long c, long d, long e)
{
	register long x0 __asm__("r21") = a;
	register long x1 __asm__("r22") = b;
	register long x2 __asm__("r23") = c;
	register long x3 __asm__("r24") = d;
	register long x4 __asm__("r25") = e;
	register long nr __asm__("r28") = n;
	__asm_syscall("r"(nr), "0"(x0), "r"(x1), "r"(x2), "r"(x3), "r"(x4))
}

static inline long __syscall6(long n, long a, long b, long c, long d, long e, long f)
{
	register long x0 __asm__("r21") = a;
	register long x1 __asm__("r22") = b;
	register long x2 __asm__("r23") = c;
	register long x3 __asm__("r24") = d;
	register long x4 __asm__("r25") = e;
	register long x5 __asm__("r26") = f;
	register long nr __asm__("r28") = n;
	__asm_syscall("r"(nr), "0"(x0), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5))
}

#define IPC_64 0
