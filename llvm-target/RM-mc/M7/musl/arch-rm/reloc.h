#define LDSO_ARCH "rm"

#define TPOFF_K 0

/* RM ELF 重定位类型（见 llvm-target/RM-mc/M4/ELFRelocs/RM.def）。
 * 静态链接只需要 REL_RELATIVE；动态链接等 M8 补齐。 */
#define REL_SYMBOLIC    R_RM_64
#define REL_RELATIVE    R_RM_RELATIVE

/* 跳到 (pc, sp)——musl 的 __unmapself 用它完成"解除映射后从栈上跳走"。
 * sp = r18，ra = r16。这里用 jr（无链接间接跳转），不能用 jal r63。 */
#define CRTJMP(pc, sp) __asm__ __volatile__( \
	"mv r18, %1 ; jr %0" : : "r"(pc), "r"(sp) : "memory" )
