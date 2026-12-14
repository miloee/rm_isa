/* RM 的 __set_thread_area：把线程指针 tp 设成 p。
 *
 * musl 的通用 C 实现依赖 SYS_set_thread_area 系统调用，RM 没有这条系统调用，
 * 它会返回 -ENOSYS，导致 __init_tp() 失败并调用 a_crash()（写地址 0）。
 * rmsim 把地址 0 也映射了所以"看起来能跑"，真内核上会在启动阶段就崩。
 *
 * 按 RM ABI v1：tp = r17，第一个参数在 r21，返回值在 r21。
 */
.text
.global __set_thread_area
.hidden __set_thread_area
.type __set_thread_area,@function
__set_thread_area:
  mv r17, r21
  li r21, 0
  jalr r0, r16, 0
