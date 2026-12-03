extern long rm_write(long fd, const void *buf, long len);
extern long rm_brk(long addr);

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

void *malloc(unsigned long n) {
  static long cur = 0;
  if (cur == 0) cur = rm_brk(0);
  long p = cur;
  cur = rm_brk(cur + (long)n);
  return (void *)p;
}
void free(void *p) { (void)p; }
