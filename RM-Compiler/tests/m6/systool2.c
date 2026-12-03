/* M6：musl 启动相关 syscall（futex/sigaction/tid/fstat/statx/getuid/sched_yield/nanosleep/mremap） */
extern long rm_set_tid_address(void *p);
extern long rm_getuid(void);
extern long rm_futex(long *uaddr, long op, long val, void *timeout);
extern long rm_rt_sigaction(long sig, const void *act, void *old, long sz);
extern long rm_sched_yield(void);
extern long rm_clock_nanosleep(long clk, long flags, const void *req, void *rem);
extern long rm_fstat(long fd, void *st);
extern long rm_statx(long dirfd, const char *path, long flags, void *buf);
extern long rm_mremap(void *old, unsigned long oldsz, unsigned long newsz, long flags, void *newaddr);
extern void puts(const char *s);
extern void print_str(const char *s);
extern void print_int(long v);

int main(void) {
  unsigned char st[128];
  unsigned char stx[256];
  long fut = 0;
  long *pw = (long *)st;
  long *px = (long *)stx;
  print_str("tid="); print_int(rm_set_tid_address((void *)0));
  print_str(" uid="); print_int(rm_getuid());
  print_str(" futex="); print_int(rm_futex(&fut, 0, 0, (void *)0));
  print_str(" sig="); print_int(rm_rt_sigaction(2, (const void *)0, (void *)0, 8));
  print_str(" yield="); print_int(rm_sched_yield());
  print_str(" nsleep="); print_int(rm_clock_nanosleep(0, 0, (const void *)0, (void *)0));
  print_str(" fstat="); print_int(rm_fstat(1, (void *)st)); print_str(":"); print_int(pw[0]);
  print_str(" statx="); print_int(rm_statx(0, ".", 0, (void *)stx)); print_str(":"); print_int(px[0]);
  print_str(" mremap="); print_int(rm_mremap((void *)0, 0, 0, 0, (void *)0));
  puts("");
  return 0;
}
