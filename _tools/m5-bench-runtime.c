/* 基准测试运行库：变参 printf 子集 + scanf 桩 + 最小 libc，供 llc -O2 编译的真实 C 程序使用。 */
typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, ty) __builtin_va_arg(ap, ty)
#define va_end(ap) __builtin_va_end(ap)

extern long rm_write(long fd, const void *buf, long len);

static void out(const char *s, long n) { if (n > 0) rm_write(1, s, n); }
static long slen(const char *s) { long n = 0; while (s[n]) n++; return n; }
static void putc_(int c) { char b = (char)c; rm_write(1, &b, 1); }
static void puts_(const char *s) { out(s, slen(s)); }

static void put_num(unsigned long v, int base, int width, int zero, int upper) {
  char buf[80];
  int n = 0;
  if (v == 0) buf[n++] = '0';
  while (v) {
    unsigned long d = v % (unsigned long)base;
    v /= (unsigned long)base;
    buf[n++] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10);
  }
  while (n < width) buf[n++] = zero ? '0' : ' ';
  while (n > 0) putc_(buf[--n]);
}

static void put_float(double d, int prec) {
  if (d < 0) { putc_('-'); d = -d; }
  unsigned long scale = 1;
  for (int i = 0; i < prec; i++) scale *= 10;
  unsigned long total = (unsigned long)(d * (double)scale + 0.5);
  unsigned long ip = total / scale;
  unsigned long frac = total % scale;
  put_num(ip, 10, 0, 0, 0);
  if (prec > 0) {
    putc_('.');
    unsigned long div = scale / 10;
    for (int i = 0; i < prec; i++) {
      putc_('0' + (int)((frac / div) % 10));
      if (div >= 10) div /= 10;
    }
  }
}

static int vprintf_(const char *fmt, va_list ap) {
  while (*fmt) {
    if (*fmt != '%') { putc_(*fmt++); continue; }
    fmt++;
    int zero = 0, width = 0, prec = -1;
    if (*fmt == '0') { zero = 1; fmt++; }
    while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); fmt++; }
    if (*fmt == '.') {
      fmt++;
      prec = 0;
      while (*fmt >= '0' && *fmt <= '9') { prec = prec * 10 + (*fmt - '0'); fmt++; }
    }
    if (*fmt == 'l') fmt++;
    char c = *fmt ? *fmt++ : 0;
    switch (c) {
    case 'd':
    case 'i': {
      long v = va_arg(ap, long);
      if (v < 0) { putc_('-'); v = -v; }
      put_num((unsigned long)v, 10, width, zero, 0);
      break;
    }
    case 'u': put_num(va_arg(ap, unsigned long), 10, width, zero, 0); break;
    case 'x': put_num(va_arg(ap, unsigned long), 16, width, zero, 0); break;
    case 'X': put_num(va_arg(ap, unsigned long), 16, width, zero, 1); break;
    case 's': puts_(va_arg(ap, const char *)); break;
    case 'c': putc_(va_arg(ap, int)); break;
    case 'f': put_float(va_arg(ap, double), prec >= 0 ? prec : 6); break;
    case '%': putc_('%'); break;
    default: break;
    }
  }
  return 0;
}

int printf(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vprintf_(fmt, ap);
  va_end(ap);
  return r;
}

int ee_printf(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vprintf_(fmt, ap);
  va_end(ap);
  return r;
}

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
unsigned long strlen(const char *s) { return (unsigned long)slen(s); }

static char heap[262144];
static unsigned long heapUsed = 0;
void *malloc(unsigned long n) {
  n = (n + 7) & ~7UL;
  if (heapUsed + n > sizeof(heap)) return (void *)0;
  void *p = &heap[heapUsed];
  heapUsed += n;
  return p;
}
void free(void *p) { (void)p; }
void *calloc(unsigned long n, unsigned long s) {
  void *p = malloc(n * s);
  if (p) memset(p, 0, n * s);
  return p;
}
int memcmp(const void *a, const void *b, unsigned long n) {
  const unsigned char *x = a, *y = b;
  for (unsigned long i = 0; i < n; i++)
    if (x[i] != y[i]) return (int)x[i] - (int)y[i];
  return 0;
}

// 这些是 libc 时间的空桩。标成 weak：有的基准自己就有同名全局变量
// （Malardalen statemate 把 @time 当成一个 i64 计数器），strong 定义必须能
// 覆盖掉桩，否则链接期报 duplicate symbol: time。
struct tms { long a, b, c, d; };
__attribute__((weak)) long times(struct tms *t) {
  if (t) { t->a = t->b = t->c = t->d = 0; }
  return 0;
}
__attribute__((weak)) long clock(void) { return 0; }
__attribute__((weak)) long time(long *t) {
  if (t) *t = 0;
  return 0;
}
void exit(int code) { (void)code; for (;;) {} }
