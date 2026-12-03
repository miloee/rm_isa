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
