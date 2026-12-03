/* M6：扩展 syscall（mmap/writev/clock_gettime/getrandom/getpid/exit_group） */
extern long rm_mmap(long addr, long len, long prot, long flags, long fd, long off);
extern long rm_writev(long fd, const void *iov, long cnt);
extern long rm_clock_gettime(long clk, void *ts);
extern long rm_getrandom(void *buf, long len, long flags);
extern long rm_getpid(void);
extern long rm_exit_group(long code);
extern char *strcpy(char *d, const char *s);
extern void puts(const char *s);
extern void print_str(const char *s);
extern void print_int(long v);

struct iovec_rm { const char *base; unsigned long len; };

int main(void) {
  char *p = (char *)rm_mmap(0, 64, 3, 0x22, -1, 0);
  unsigned char rb[4];
  long ts[2] = { 1, 2 };
  struct iovec_rm v[2];
  if ((long)p <= 0) { puts("mmap-fail"); return 1; }
  strcpy(p, "mmap-ok\n");
  v[0].base = p; v[0].len = 8;
  v[1].base = "writev-ok\n"; v[1].len = 10;
  rm_writev(1, (const void *)v, 2);
  rm_clock_gettime(0, (void *)ts);
  print_str("ts="); print_int(ts[0]); print_str(","); print_int(ts[1]); puts("");
  rm_getrandom((void *)rb, 4, 0);
  print_str("rnd="); print_int(rb[0]); print_str(" "); print_int(rb[1]);
  print_str(" "); print_int(rb[2]); print_str(" "); print_int(rb[3]); puts("");
  print_str("pid="); print_int(rm_getpid()); puts("");
  rm_exit_group(7);
  return 0;
}
