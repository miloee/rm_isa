#define LDSO_ARCH "rm"

#define TPOFF_K 0

/* RM ELF 重定位类型（见 llvm-target/RM-mc/M4/ELFRelocs/RM.def）。
 * 静态链接只需要 REL_RELATIVE；动态链接等 M8 补齐。 */
#define REL_SYMBOLIC    R_RM_64
#define REL_RELATIVE    R_RM_RELATIVE
