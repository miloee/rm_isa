// RM 定参 printf：格式串 + 最多 6 个 64 位参数（RM 后端不支持可变参数）
// 支持 %s %c %d %i %u %x %X %p %ld %lu %lx %f，允许 0 填充与宽度、.精度
// 浮点值按“双精度原始位模式”放在整数参数里（rmcc 的调用约定即如此）
extern char _out[];
extern long _outlen;

static void ep_putc(long c) {
  if (_outlen < 8191) {
    _out[_outlen] = (char)c;
    _outlen = _outlen + 1;
    _out[_outlen] = 0;
  }
}

static void ep_puts(const char *s) { while (*s) { ep_putc((long)(unsigned char)*s); s = s + 1; } }

static void ep_num(unsigned long v, long base, long width, long zeroPad, long neg, long upper) {
  char buf[80];
  long n = 0;
  long i;
  unsigned long x = v;
  unsigned long b = (unsigned long)base;
  if (x == 0) { buf[0] = '0'; n = 1; }
  while (x != 0) {
    long d = (long)(x % b);
    x = x / b;
    if (d < 10) buf[n] = (char)(48 + d);
    else buf[n] = (char)((upper ? 55 : 87) + d);
    n = n + 1;
  }
  long total = n + (neg ? 1 : 0);
  if (zeroPad) {
    if (neg) ep_putc('-');
    for (i = total; i < width; i = i + 1) ep_putc('0');
    for (i = n - 1; i >= 0; i = i - 1) ep_putc(buf[i]);
  } else {
    for (i = total; i < width; i = i + 1) ep_putc(' ');
    if (neg) ep_putc('-');
    for (i = n - 1; i >= 0; i = i - 1) ep_putc(buf[i]);
  }
}

static double ep_bits2d(long bits) {
  union { long i; double d; } u;
  u.i = bits;
  return u.d;
}

static void ep_fixed(double v, long prec) {
  long neg = 0;
  long k;
  if (v != v) { ep_puts("nan"); return; }
  if (v > 1.0e18) { ep_puts("inf"); return; }
  if (v < 0.0) { neg = 1; v = 0.0 - v; }
  unsigned long ip = (unsigned long)v;
  double frac = v - (double)ip;
  double r = 1.0;
  for (k = 0; k < prec; k = k + 1) r = r * 0.1;
  frac = frac + r * 0.5;
  if (frac >= 1.0) { frac = frac - 1.0; ip = ip + 1; }
  if (neg) ep_putc('-');
  ep_num(ip, 10, 0, 0, 0, 0);
  if (prec > 0) {
    ep_putc('.');
    for (k = 0; k < prec; k = k + 1) {
      frac = frac * 10.0;
      long d = (long)frac;
      ep_putc(48 + d);
      frac = frac - (double)d;
    }
  }
}

static long ep_fmt(const char *fmt, long a0, long a1, long a2, long a3, long a4, long a5) {
  long args[6];
  long ai = 0;
  long width;
  long zero;
  long prec;
  long lng;
  long upper;
  char spec;
  const char *p = fmt;
  args[0] = a0; args[1] = a1; args[2] = a2; args[3] = a3; args[4] = a4; args[5] = a5;
  while (*p) {
    if (*p != '%') { ep_putc((long)(unsigned char)*p); p = p + 1; continue; }
    p = p + 1;
    if (*p == '%') { ep_putc('%'); p = p + 1; continue; }
    zero = 0; width = 0; prec = 6; lng = 0; upper = 0;
    if (*p == '0') { zero = 1; p = p + 1; }
    while (*p >= '0' && *p <= '9') { width = width * 10 + (*p - '0'); p = p + 1; }
    if (*p == '.') {
      prec = 0; p = p + 1;
      while (*p >= '0' && *p <= '9') { prec = prec * 10 + (*p - '0'); p = p + 1; }
    }
    if (*p == 'l' || *p == 'z' || *p == 't') { lng = 1; p = p + 1; if (*p == 'l') p = p + 1; }
    spec = *p;
    if (spec) p = p + 1;
    long arg = args[ai];
    ai = ai + 1;
    if (spec == 'd' || spec == 'i' || spec == 'D') {
      long sv = arg;
      if (sv < 0) ep_num((unsigned long)(0 - sv), 10, width, zero, 1, 0);
      else ep_num((unsigned long)sv, 10, width, zero, 0, 0);
    } else if (spec == 'u' || spec == 'U') {
      ep_num((unsigned long)arg, 10, width, zero, 0, 0);
    } else if (spec == 'x' || spec == 'X' || spec == 'p') {
      upper = spec == 'X';
      if (spec == 'p') ep_puts("0x");
      ep_num(lng ? (unsigned long)arg : (unsigned long)(arg & 0xffffffffL), 16, width, zero, 0, upper);
    } else if (spec == 'c') {
      ep_putc(arg & 0xffL);
    } else if (spec == 's') {
      ep_puts((const char *)arg);
    } else if (spec == 'f' || spec == 'F') {
      ep_fixed(ep_bits2d(arg), prec);
    } else {
      ep_putc('%'); ep_putc((long)spec);
    }
  }
  return _outlen;
}

int printf(const char *fmt, long a0, long a1, long a2, long a3, long a4, long a5) {
  return (int)ep_fmt(fmt, a0, a1, a2, a3, a4, a5);
}

int ee_printf(const char *fmt, long a0, long a1, long a2, long a3, long a4, long a5) {
  return (int)ep_fmt(fmt, a0, a1, a2, a3, a4, a5);
}
