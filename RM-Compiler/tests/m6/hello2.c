extern void puts(const char *);
extern void print_int(long);
extern void print_hex(unsigned long);
extern void *malloc(unsigned long);
extern void *memset(void *, int, unsigned long);

int main(void) {
  char *p;
  puts("RM libc-lite: puts works");
  print_int(12345); puts(" <- print_int(12345)");
  print_int(-678); puts(" <- print_int(-678)");
  print_hex(0xdeadbeefUL); puts(" <- print_hex(0xdeadbeef)");
  p = (char *)malloc(32);
  if (p == 0) { puts("malloc failed"); return 1; }
  memset(p, 'A', 31);
  p[31] = 0;
  puts(p);
  return 0;
}
