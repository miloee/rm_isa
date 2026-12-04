/* 动态指令数对比用的最小运行库：所有输出/系统调用都是 no-op，程序只做计算。
 * 双方（RM、RV64）用同一份源码编译，scanf 固定返回 300（Dhrystone 确定性）。 */
typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, ty) __builtin_va_arg(ap, ty)
#define va_end(ap) __builtin_va_end(ap)

long rm_write(long fd, const void *buf, long len) { (void)fd; (void)buf; return len; }
int printf(const char *fmt, ...) { (void)fmt; return 0; }
int ee_printf(const char *fmt, ...) { (void)fmt; return 0; }
int puts(const char *s) { (void)s; return 0; }
int scanf(const char *fmt, ...) {
  (void)fmt;
  va_list ap;
  va_start(ap, fmt);
  int *p = va_arg(ap, int *);
  if (p) *p = 300;
  va_end(ap);
  return 1;
}
void *memcpy(void *d, const void *s, unsigned long n) {
  char *dd = (char *)d; const char *ss = (const char *)s;
  while (n--) *dd++ = *ss++;
  return d;
}
void *memset(void *d, int c, unsigned long n) {
  char *dd = (char *)d; while (n--) *dd++ = (char)c; return d;
}
char *strcpy(char *d, const char *s) { char *p = d; while ((*p++ = *s++)) {} return d; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
unsigned long strlen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static char heap[262144];
static unsigned long used;
void *malloc(unsigned long n) {
  n = (n + 7) & ~7UL;
  if (used + n > sizeof(heap)) return (void *)0;
  void *p = &heap[used]; used += n; return p;
}
void free(void *p) { (void)p; }
struct tms { long a, b, c, d; };
long times(struct tms *t) { if (t) { t->a = t->b = t->c = t->d = 0; } return 0; }
long clock(void) { return 0; }
long time(long *t) { if (t) *t = 0; return 0; }
void exit(int code) { (void)code; for (;;) {} }
