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
void *memmove(void *d, const void *s, unsigned long n) {
  unsigned char *dd = (unsigned char *)d;
  const unsigned char *ss = (const unsigned char *)s;
  if (dd < ss) {
    while (n--) *dd++ = *ss++;
  } else {
    dd += n; ss += n;
    while (n--) *--dd = *--ss;
  }
  return d;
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

/* MiBench 的部分内核把它们原来的 main 留在 TU 里（入口被 -Dmain=<name> 改名，
 * 真正跑的是 port_rm 的驱动），那个 main 引用了 stdio 的文件 API。这些路径
 * 永远不会被执行，但链接器要求符号存在——补最小桩。
 * 注意 fopen 返回 NULL：万一真的被执行，内核自己的 "cannot open" 分支会走，
 * 不会静默读进垃圾数据。 */
typedef struct __rm_FILE FILE;
FILE *fopen(const char *path, const char *mode) {
  (void)path; (void)mode;
  return (FILE *)0;
}
int fclose(FILE *f) { (void)f; return 0; }
int ferror(FILE *f) { (void)f; return 0; }
int fscanf(FILE *f, const char *fmt, ...) {
  (void)f; (void)fmt;
  return -1; /* EOF */
}
int putchar(int c) { putc_(c); return c; }
int puts(const char *s) { puts_(s); putc_('\n'); return 0; }
unsigned long fread(void *buf, unsigned long sz, unsigned long n, FILE *f) {
  (void)buf; (void)sz; (void)n; (void)f;
  return 0; /* 桩：任何依赖真实读盘的内核都会在自检里失败，不会静默通过 */
}
void perror(const char *s) { (void)s; }
int getc(FILE *f) { (void)f; return -1; /* EOF */ }
int isxdigit(int c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
         (c >= 'A' && c <= 'F');
}
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isspace(int c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' ||
         c == '\r';
}
int isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
int isalnum(int c) { return isalpha(c) || isdigit(c); }
char *strchr(const char *s, int c) {
  do {
    if (*s == (char)c) return (char *)s;
  } while (*s++);
  return (char *)0;
}
char *strrchr(const char *s, int c) {
  const char *r = (char *)0;
  do {
    if (*s == (char)c) r = s;
  } while (*s++);
  return (char *)r;
}
int fgetc(FILE *f) { (void)f; return -1; }
/* stdout/stderr 只是"另一个 fd"：fprintf 直接走 printf 的输出通道。 */
FILE *const stdout = (FILE *)1;
FILE *const stderr = (FILE *)2;
int fflush(FILE *f) { (void)f; return 0; }
int fprintf(FILE *f, const char *fmt, ...) {
  (void)f;
  va_list ap;
  va_start(ap, fmt);
  int r = vprintf_(fmt, ap);
  va_end(ap);
  return r;
}
int strncmp(const char *a, const char *b, unsigned long n) {
  while (n && *a && *a == *b) { a++; b++; n--; }
  if (!n) return 0;
  return (unsigned char)*a - (unsigned char)*b;
}
