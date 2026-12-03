extern long rm_write(long fd, const void *buf, long len);
extern long rm_brk(long addr);

/* ---- M6 varargs support (va_list is a compiler-provided void* cursor) ---- */
typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, ty) __builtin_va_arg(ap, ty)
#define va_end(ap) __builtin_va_end(ap)

long strlen(const char *s) { long n = 0; while (s[n]) n++; return n; }

void *memcpy(void *d, const void *s, unsigned long n) {
  unsigned char *dd = d; const unsigned char *ss = s;
  for (unsigned long i = 0; i < n; i++) dd[i] = ss[i];
  return d;
}

void *memset(void *d, int c, unsigned long n) {
  unsigned char *dd = d;
  for (unsigned long i = 0; i < n; i++) dd[i] = (unsigned char)c;
  return d;
}

long write(int fd, const void *buf, long n) { return rm_write(fd, buf, n); }

void putchar(int c) { char b = (char)c; rm_write(1, &b, 1); }

void puts(const char *s) { rm_write(1, s, strlen(s)); rm_write(1, "\n", 1); }

/* 不带换行地输出一个字符串（rm_printf 的 %s 用）。 */
void print_str(const char *s) { rm_write(1, s, strlen(s)); }

void print_hex(unsigned long v) {
  char buf[20]; int i = 0;
  if (v == 0) { putchar('0'); return; }
  while (i < 19) {
    unsigned d;
    char ch;
    if (v == 0) break;
    d = (unsigned)(v & 0xf);
    if (d < 10) ch = (char)('0' + d);
    else ch = (char)('a' + d - 10);
    buf[i++] = ch;
    v >>= 4;
  }
  while (i-- > 0) putchar(buf[i]);
}

void print_int(long v) {
  char buf[24]; int i = 0;
  unsigned long u;
  if (v < 0) { putchar('-'); u = (unsigned long)(-v); } else u = (unsigned long)v;
  if (u == 0) { putchar('0'); return; }
  while (i < 23) {
    if (u == 0) break;
    buf[i++] = (char)('0' + (u % 10));
    u /= 10;
  }
  while (i-- > 0) putchar(buf[i]);
}

/* 无符号十进制输出（rm_printf 的 %lu 用）。 */
void print_uint(unsigned long u) {
  char buf[24]; int i = 0;
  if (u == 0) { putchar('0'); return; }
  while (i < 23) {
    if (u == 0) break;
    buf[i++] = (char)('0' + (u % 10));
    u /= 10;
  }
  while (i-- > 0) putchar(buf[i]);
}

/* ---- M6: printf 风格变参函数 -------------------------------------------
 * 支持的转换：%d %x %s %c %ld %lx %lu %%。位置参数不支持宽度/精度。
 * 变参走 RM 的 va_start/va_arg：游标从 r22 (fmt 占用 r21) 开始，
 * 依次走完保存的 r22..r28，再无缝进入调用者的栈参数区。
 */
void rm_printf(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  while (*fmt != 0) {
    char c = *fmt++;
    if (c != '%') { putchar(c); continue; }
    c = *fmt++;
    if (c == 'd') {
      print_int((long)va_arg(ap, int));
    } else if (c == 'x') {
      print_hex((unsigned long)(unsigned)va_arg(ap, unsigned));
    } else if (c == 's') {
      print_str(va_arg(ap, char *));
    } else if (c == 'c') {
      putchar(va_arg(ap, int));
    } else if (c == 'l') {
      c = *fmt++;
      if (c == 'd') {
        print_int(va_arg(ap, long));
      } else if (c == 'x') {
        print_hex((unsigned long)va_arg(ap, long));
      } else if (c == 'u') {
        print_uint(va_arg(ap, unsigned long));
      } else {
        putchar('%'); putchar('l'); putchar(c);
      }
    } else if (c == '%') {
      putchar('%');
    } else {
      putchar('%'); putchar(c);
    }
  }
  va_end(ap);
}

void *malloc(unsigned long n) {
  static long cur = 0;
  if (cur == 0) cur = rm_brk(0);
  long p = cur;
  cur = rm_brk(cur + (long)n);
  return (void *)p;
}
void free(void *p) { (void)p; }
int strcmp(const char *a, const char *b) {
  while (*a && *a == *b) { a++; b++; }
  return (int)((unsigned char)*a - (unsigned char)*b);
}
char *strcpy(char *d, const char *s) { char *p = d; while ((*p++ = *s++)) {} return d; }

static void qswap(char *a, char *b, unsigned long sz) {
  unsigned long i;
  for (i = 0; i < sz; i++) { char t = a[i]; a[i] = b[i]; b[i] = t; }
}

void qsort(void *base, unsigned long n, unsigned long sz, int (*cmp)(const void *, const void *)) {
  char *b = (char *)base;
  unsigned long i, j;
  /* 插入排序：小数组足够，行为确定、便于差分验证 */
  for (i = 1; i < n; i++) {
    j = i;
    while (j > 0 && cmp(b + (j - 1) * sz, b + j * sz) > 0) {
      qswap(b + (j - 1) * sz, b + j * sz, sz);
      j--;
    }
  }
}

char *strstr(const char *hay, const char *needle) {
  unsigned long i, j;
  if (!*needle) return (char *)hay;
  for (i = 0; hay[i]; i++) {
    for (j = 0; needle[j] && hay[i + j] == needle[j]; j++) {}
    if (!needle[j]) return (char *)(hay + i);
  }
  return (char *)0;
}

long strtol(const char *s, char **end, int base) {
  long v = 0;
  int neg = 0;
  if (base == 0) {
    base = 10;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    else if (s[0] == '0') { base = 8; }
  }
  if (*s == '-') { neg = 1; s++; }
  else if (*s == '+') s++;
  for (;; s++) {
    int d;
    if (*s >= '0' && *s <= '9') d = *s - '0';
    else if (base == 16 && *s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
    else if (base == 16 && *s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
    else break;
    if (d >= base) break;
    v = v * base + d;
  }
  if (end) *end = (char *)s;
  return neg ? -v : v;
}

/* snprintf：把格式化结果写进缓冲区（子集：%d/%ld/%u/%x/%s/%c/%% + 宽度与补零） */
typedef struct { char *out; unsigned long cap; unsigned long pos; } sbuf_t;
static void sb_putc(sbuf_t *b, char c) {
  if (b->pos + 1 < b->cap) b->out[b->pos] = c;
  b->pos++;
}
static void sb_puts(sbuf_t *b, const char *s) {
  while (*s) { sb_putc(b, *s); s++; }
}
static void sb_num(sbuf_t *b, unsigned long v, int base, int width, int zero, int is_neg) {
  char tmp[24]; int i = 0, pad;
  if (v == 0) tmp[i++] = '0';
  while (v) {
    unsigned long d = v % (unsigned long)base;
    tmp[i++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
    v /= (unsigned long)base;
  }
  if (is_neg) sb_putc(b, '-');
  for (pad = i; pad < width; pad++) sb_putc(b, zero ? '0' : ' ');
  while (i > 0) sb_putc(b, tmp[--i]);
}
int vsnprintf(char *out, unsigned long cap, const char *fmt, __builtin_va_list ap) {
  sbuf_t b; b.out = out; b.cap = cap; b.pos = 0;
  while (*fmt) {
    if (*fmt != '%') { sb_putc(&b, *fmt++); continue; }
    fmt++;
    int zero = 0, width = 0, islong = 0;
    if (*fmt == '0') { zero = 1; fmt++; }
    while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); fmt++; }
    if (*fmt == 'l') { islong = 1; fmt++; }
    char c = *fmt ? *fmt++ : 0;
    switch (c) {
    case 'd': {
      long v = islong ? __builtin_va_arg(ap, long)
                      : (long)__builtin_va_arg(ap, int);
      if (v < 0) sb_num(&b, (unsigned long)(-v), 10, width, zero, 1);
      else sb_num(&b, (unsigned long)v, 10, width, zero, 0);
      break;
    }
    case 'u':
      sb_num(&b, islong ? __builtin_va_arg(ap, unsigned long)
                        : (unsigned long)__builtin_va_arg(ap, unsigned int),
             10, width, zero, 0);
      break;
    case 'x':
      sb_num(&b, islong ? __builtin_va_arg(ap, unsigned long)
                        : (unsigned long)__builtin_va_arg(ap, unsigned int),
             16, width, zero, 0);
      break;
    case 's': sb_puts(&b, __builtin_va_arg(ap, const char *)); break;
    case 'c': sb_putc(&b, (char)__builtin_va_arg(ap, int)); break;
    case '%': sb_putc(&b, '%'); break;
    default: break;
    }
  }
  if (cap) out[b.pos < cap ? b.pos : cap - 1] = 0;
  return (int)b.pos;
}
int snprintf(char *out, unsigned long cap, const char *fmt, ...) {
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  int r = vsnprintf(out, cap, fmt, ap);
  __builtin_va_end(ap);
  return r;
}

/* libatomic 风格的单核实现（llc 把 C11 atomics 展开成这些调用） */
unsigned int __atomic_load_4(const void *p, int mo) { (void)mo; return *(const volatile unsigned int *)p; }
unsigned long __atomic_load_8(const void *p, int mo) { (void)mo; return *(const volatile unsigned long *)p; }
void __atomic_store_4(void *p, unsigned int v, int mo) { (void)mo; *(volatile unsigned int *)p = v; }
void __atomic_store_8(void *p, unsigned long v, int mo) { (void)mo; *(volatile unsigned long *)p = v; }
unsigned int __atomic_fetch_add_4(void *p, unsigned int v, int mo) {
  (void)mo; unsigned int old = *(volatile unsigned int *)p; *(volatile unsigned int *)p = old + v; return old;
}
unsigned long __atomic_fetch_add_8(void *p, unsigned long v, int mo) {
  (void)mo; unsigned long old = *(volatile unsigned long *)p; *(volatile unsigned long *)p = old + v; return old;
}
unsigned int __atomic_fetch_sub_4(void *p, unsigned int v, int mo) {
  (void)mo; unsigned int old = *(volatile unsigned int *)p; *(volatile unsigned int *)p = old - v; return old;
}
int __atomic_compare_exchange_4(void *p, void *expected, void *desired, int weak, int s, int f) {
  (void)weak; (void)s; (void)f;
  unsigned int e = *(unsigned int *)expected;
  unsigned int cur = *(volatile unsigned int *)p;
  if (cur == e) { *(volatile unsigned int *)p = *(unsigned int *)desired; return 1; }
  *(unsigned int *)expected = cur;
  return 0;
}
int __atomic_compare_exchange_8(void *p, void *expected, void *desired, int weak, int s, int f) {
  (void)weak; (void)s; (void)f;
  unsigned long e = *(unsigned long *)expected;
  unsigned long cur = *(volatile unsigned long *)p;
  if (cur == e) { *(volatile unsigned long *)p = *(unsigned long *)desired; return 1; }
  *(unsigned long *)expected = cur;
  return 0;
}
