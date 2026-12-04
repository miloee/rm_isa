
/* i32 legality differential test: signed/unsigned arith, shifts, compares,
   i32<->i64 conversions, f32<->i32 bitcast, narrow types. */
union fb { float f; int i; };

__attribute__((noinline)) int s_add(int a, int b) { return a + b; }
__attribute__((noinline)) int s_sub(int a, int b) { return a - b; }
__attribute__((noinline)) int s_mul(int a, int b) { return a * b; }
__attribute__((noinline)) int s_div(int a, int b) {
  if (!b || (a == (int)0x80000000 && b == -1)) return 0;
  return a / b;
}
__attribute__((noinline)) int s_rem(int a, int b) {
  if (!b || (a == (int)0x80000000 && b == -1)) return 0;
  return a % b;
}
__attribute__((noinline)) int s_shl(int a, int b) {
  return (int)((unsigned)a << (b & 31));
}
__attribute__((noinline)) int s_shr(int a, int b) { return (unsigned)a >> (b & 31); }
__attribute__((noinline)) int s_sar(int a, int b) { return a >> (b & 31); }
__attribute__((noinline)) int s_and(int a, int b) { return a & b; }
__attribute__((noinline)) int s_or(int a, int b) { return a | b; }
__attribute__((noinline)) int s_xor(int a, int b) { return a ^ b; }

__attribute__((noinline)) unsigned u_div(unsigned a, unsigned b) { return b ? a / b : 0; }
__attribute__((noinline)) unsigned u_rem(unsigned a, unsigned b) { return b ? a % b : 0; }
__attribute__((noinline)) unsigned u_shr(unsigned a, unsigned b) { return a >> (b & 31); }

__attribute__((noinline)) int s_lt(int a, int b) { return a < b; }
__attribute__((noinline)) int s_le(int a, int b) { return a <= b; }
__attribute__((noinline)) int u_lt(unsigned a, unsigned b) { return a < b; }
__attribute__((noinline)) int u_le(unsigned a, unsigned b) { return a <= b; }
__attribute__((noinline)) int u_gt(unsigned a, unsigned b) { return a > b; }

/* constant compares (immediate folds) */
__attribute__((noinline)) int c_lt(int a) { return a < 100; }
__attribute__((noinline)) int c_ule(unsigned a) { return a <= 7u; }
__attribute__((noinline)) int c_uge(unsigned a) { return a >= 0x80000000u; }

/* i32 -> i64 conversions in both directions */
__attribute__((noinline)) long sext_to_long(int a) { return a; }
__attribute__((noinline)) long zext_to_long(unsigned a) { return a; }
__attribute__((noinline)) int trunc_from_long(long a) { return (int)a; }
__attribute__((noinline)) long narrow(long a) { return (unsigned char)a; }
__attribute__((noinline)) long narrows(long a) { return (signed char)a; }

/* bitcast float -> int (canonical low-32 pattern) */
__attribute__((noinline)) int fbits(float f) { union fb u; u.f = f; return u.i; }
__attribute__((noinline)) float ibits(int i) { union fb u; u.i = i; return u.f; }

static unsigned hash;

static void mix1(long v) { hash = (hash * 16777619u) ^ (unsigned)v; }

int main(void) {
  static const int vals[20] = {
      0,        1,         -1,          2,          -2,
      7,        -7,        255,         256,        -256,
      0x7fffffff, (int)0x80000000u, (int)0x80000001u, (int)0xffffffffu,
      0x12345678, (int)0xedcba988u, 0x40000000, (int)0xc0000000u,
      0x10000,  -0x10000};
  int i, j;
  for (i = 0; i < 20; i++) {
    int a = vals[i];
    for (j = 0; j < 20; j++) {
      int b = vals[j];
      mix1((long)s_add(a, b));
      mix1((long)s_sub(a, b));
      mix1((long)s_mul(a, b));
      mix1((long)s_div(a, b));
      mix1((long)s_rem(a, b));
      mix1((long)s_shl(a, b));
      mix1((long)s_shr(a, b));
      mix1((long)s_sar(a, b));
      mix1((long)s_and(a, b));
      mix1((long)s_or(a, b));
      mix1((long)s_xor(a, b));
      mix1((long)u_div((unsigned)a, (unsigned)b));
      mix1((long)u_rem((unsigned)a, (unsigned)b));
      mix1((long)u_shr((unsigned)a, (unsigned)b));
      mix1(s_lt(a, b));
      mix1(s_le(a, b));
      mix1(u_lt((unsigned)a, (unsigned)b));
      mix1(u_le((unsigned)a, (unsigned)b));
      mix1(u_gt((unsigned)a, (unsigned)b));
      mix1(c_lt(a));
      mix1(c_ule((unsigned)a));
      mix1(c_uge((unsigned)a));
      mix1(sext_to_long(a));
      mix1(zext_to_long((unsigned)a));
      mix1(trunc_from_long((long)a * 0x100000001L));
      mix1(narrow((long)a * 3));
      mix1(narrows((long)a * 3));
      mix1(fbits((float)a * 0.5f));
      mix1(fbits(ibits(a)));
    }
  }
  /* shift-by-zero runtime cases: srlw canonicalisation */
  {
    volatile int n = 0;
    unsigned x = 0x80000000u;
    mix1((long)(x >> n));
    mix1((long)((unsigned)x / 1u));
    mix1((long)((unsigned)x % 3u));
    mix1((long)(x << n));
  }
  return (int)(hash & 0x7f);
}
