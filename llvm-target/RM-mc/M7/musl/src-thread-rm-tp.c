/* 没有线程指针寄存器时的"主线程 pthread 结构体"。
 *
 * arch/rm/pthread_arch.h 的 __get_tp() 返回这里的地址，
 * musl 的 __pthread_self() 在 !TLS_ABOVE_TP 分支下就是 __get_tp()，
 * 于是单线程进程始终拿到这个静态结构体。
 *
 * 结构体放在 .bss，由 __libc_start_main -> __init_libc -> __init_tp 初始化
 * （填 self / tid 等）。多线程需要真正的 tp 才能工作，这里只支持单线程。
 */
#include "pthread_impl.h"

static struct __pthread __rm_main_pthread;

pthread_t __rm_default_pthread = &__rm_main_pthread;
