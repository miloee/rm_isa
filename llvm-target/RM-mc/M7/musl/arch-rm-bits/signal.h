#if defined(_POSIX_SOURCE) || defined(_POSIX_C_SOURCE) \
 || defined(_XOPEN_SOURCE) || defined(_GNU_SOURCE) || defined(_BSD_SOURCE)

#if defined(_XOPEN_SOURCE) || defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
# define MINSIGSTKSZ 2048
# define SIGSTKSZ 8192
#endif

/* RM 的 mcontext（RM ABI v1）：
 *
 * 统一寄存器文件：整数与全部标量浮点都在 r0..r63 里，没有独立的 FP 寄存器文件，
 * 也没有 FP 状态/控制寄存器，所以 mcontext 只保存 64 个 GPR 加上 PC。
 *
 *   __gregs[i] : 被中断时的 r_i（i = 0..63；r16=ra、r17=tp、r18=sp 也在其中）
 *   __pc       : 被中断时的 PC
 *
 * 这是用户态可见的信号帧布局（内核在构造信号帧时填写；rt_sigreturn 从
 * ucontext_t::uc_mcontext 恢复）。信号投递本身由内核实现，本仓库尚未实现
 * 特权架构——这里只固定 ABI 布局。
 */
typedef unsigned long __rm_mc_gp_state[64];

typedef struct mcontext_t {
	__rm_mc_gp_state __gregs;
	unsigned long __pc;
} mcontext_t;

#if defined(_GNU_SOURCE)
/* 注意：REG_PC 不对应通用寄存器号，指 mcontext_t.__pc（占位值 0x40）。 */
#define REG_PC 0x40
#define REG_RA 16
#define REG_TP 17
#define REG_SP 18
#define REG_S0 8
#define REG_S1 9
#define REG_A0 21
#define REG_S2 19
#endif

#if defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
typedef unsigned long greg_t;
typedef unsigned long gregset_t[64];
struct sigcontext {
	gregset_t gregs;
	unsigned long pc;
};
#endif

struct sigaltstack {
	void *ss_sp;
	int ss_flags;
	size_t ss_size;
};

typedef struct __ucontext
{
	unsigned long uc_flags;
	struct __ucontext *uc_link;
	stack_t uc_stack;
	sigset_t uc_sigmask;
	mcontext_t uc_mcontext;
} ucontext_t;

#define SA_NOCLDSTOP 1
#define SA_NOCLDWAIT 2
#define SA_SIGINFO   4
#define SA_ONSTACK   0x08000000
#define SA_RESTART   0x10000000
#define SA_NODEFER   0x40000000
#define SA_RESETHAND 0x80000000
/* 与 aarch64/arm/x86-64/powerpc/s390x 一致：libc 通过 sa_restorer 提供
 * rt_sigreturn 跳板（musl 的 __restore/__restore_rt 在 src/signal/rm/restore.s），
 * 内核在投递时把 sa_restorer 写进 ra。RM 没有 vDSO，所以不像 riscv64/
 * loongarch64 那样由内核 vDSO 提供 __kernel_rt_sigreturn。 */
#define SA_RESTORER  0x04000000

#endif

#define SIGHUP     1
#define SIGINT     2
#define SIGQUIT    3
#define SIGILL     4
#define SIGTRAP    5
#define SIGABRT    6
#define SIGIOT     SIGABRT
#define SIGBUS     7
#define SIGFPE     8
#define SIGKILL    9
#define SIGUSR1   10
#define SIGSEGV   11
#define SIGUSR2   12
#define SIGPIPE   13
#define SIGALRM   14
#define SIGTERM   15
#define SIGSTKFLT 16
#define SIGCHLD   17
#define SIGCONT   18
#define SIGSTOP   19
#define SIGTSTP   20
#define SIGTTIN   21
#define SIGTTOU   22
#define SIGURG    23
#define SIGXCPU   24
#define SIGXFSZ   25
#define SIGVTALRM 26
#define SIGPROF   27
#define SIGWINCH  28
#define SIGIO     29
#define SIGPOLL   SIGIO
#define SIGPWR    30
#define SIGSYS    31
#define SIGUNUSED SIGSYS

#define _NSIG     65
