#define LDSO_ARCH "rm"

#define TPOFF_K 0

/* RM ELF 重定位类型（见 llvm-target/RM-mc/M4/ELFRelocs/RM.def）。
 * 静态链接用 REL_SYMBOLIC / REL_RELATIVE；动态链接器还要 REL_PLT
 * （PLT 槽）和动态 TLS 的 REL_DTPMOD / REL_DTPOFF。 */
#define REL_SYMBOLIC    R_RM_64
#define REL_GOT         R_RM_GLOB_DAT
#define REL_PLT         R_RM_JUMP_SLOT
#define REL_RELATIVE    R_RM_RELATIVE
#define REL_DTPMOD      R_RM_TLS_DTPMOD64
#define REL_DTPOFF      R_RM_TLS_DTPREL64
#define REL_TPOFF       R_RM_TLS_TPREL

/* 跳到 (pc, sp)——musl 的 __unmapself 用它完成"解除映射后从栈上跳走"，
 * ldso 的 __dls2 之后也用它把控制权交给程序入口。
 * sp = r18，ra = r16。这里用 jr（无链接间接跳转），不能用 jal r63。 */
#define CRTJMP(pc, sp) __asm__ __volatile__( \
	"mv r18, %1 ; jr %0" : : "r"(pc), "r"(sp) : "memory" )
