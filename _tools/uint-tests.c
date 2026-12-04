/* uint-tests.c - unsigned integer (u8/u16/u32/u64) differential test for the
 * RM backend + simulator.
 *
 * The same source is built two ways:
 *   native: gcc -O1 -DNATIVE [-DUINT_SECTION=n] uint-tests.c -o native
 *           -> main() prints the accumulated 32-bit hash as "%08x"
 *   RM:     clang -O0|-O2 -S -emit-llvm -> llc -mtriple=rm -> ld.lld
 *           -> main() returns the same 32-bit hash in its i32 return value
 *              (low 32 bits of r21, read with spike-rm --dump-regs)
 * _tools/uint-check.sh compares the two. Section 0 runs everything; sections
 * 1..7 isolate one group so a failure is diagnosable.
 *
 * Well-definedness: every operation here is defined C:
 *   - division/remainder never sees a zero divisor (guard below),
 *   - shift counts are always < the operand width (C UB otherwise; the ISA
 *     masks shift counts to 5/6 bits, that path is covered at ISA level by
 *     _tools/sim-wop-check.py via srlw shamt 32/33),
 *   - no signed overflow, no out-of-range float->integer conversion.
 * Inputs come from a fixed-seed xorshift PRNG, so both builds see identical
 * values; boundary values (0, 1, 2^31-1, 2^31, 2^31+1, 2^32-1, 2^32-2) are
 * injected deterministically by pick().
 */

#ifdef NATIVE
#include <stdio.h>
#endif

static unsigned g_hash;
static volatile unsigned g_seed;

/* helpers return the running hash (never void): the RM backend's RET pseudo
 * carries an implicit use of r21, and -verify-machineinstrs rejects a void
 * function whose RET reads an undefined r21 (pre-existing backend issue,
 * unrelated to unsigned codegen). Returning a value keeps the verifier on. */
static unsigned mix(unsigned v) {
  g_hash = (g_hash * 16777619u) ^ v;
  return g_hash;
}
static unsigned mix64(unsigned long long v) {
  mix((unsigned)v);
  mix((unsigned)(v >> 32));
  return g_hash;
}
static unsigned reset(unsigned s) {
  g_seed = s ? s : 0x9e3779b9u;
  g_hash = 0x811c9dc5u;
  return g_hash;
}
static unsigned next32(void) {
  unsigned x = g_seed;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  g_seed = x;
  return x;
}
/* boundary-injecting value generator: 0, 1, INT32_MAX, 2^31, 2^32-1,
   2^31+1, 2^32-3, random */
static unsigned pick(void) {
  unsigned r = next32();
  switch (r & 7) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 0x7fffffffu;
    case 3: return 0x80000000u;
    case 4: return 0xffffffffu;
    case 5: return 0x80000001u;
    case 6: return 0xfffffffdu;
    default: return next32();
  }
}

/* ---- 1: u8/u16/u32 add/sub/mul/div/rem over boundary + random values ---- */
static unsigned sec_arith(void) {
  unsigned i;
  reset(0x11111111u);
  for (i = 0; i < 200; i++) {
    unsigned a = pick(), b = pick();
    unsigned ub = b ? b : 1u;
    unsigned char a8 = (unsigned char)a, b8 = (unsigned char)b;
    unsigned short a16 = (unsigned short)a, b16 = (unsigned short)b;
    unsigned ub8 = b8 ? b8 : 1u;
    unsigned ub16 = b16 ? b16 : 1u;
    /* u32 */
    mix(a + b);
    mix(a - b);
    mix(a * b);
    mix(a / ub);
    mix(a % ub);
    /* u8: + - * happen in int after promotion, / % forced unsigned */
    mix((unsigned char)(a8 + b8));
    mix((unsigned char)(a8 - b8));
    mix((unsigned char)(a8 * b8));
    mix((unsigned)a8 / ub8);
    mix((unsigned)a8 % ub8);
    /* u16 */
    mix((unsigned short)(a16 + b16));
    mix((unsigned short)(a16 - b16));
    mix((unsigned short)(a16 * b16));
    mix((unsigned)a16 / ub16);
    mix((unsigned)a16 % ub16);
  }
  /* constant divisors: strength reduction to mulhu/magic constants */
  for (i = 0; i < 32; i++) {
    unsigned a = pick();
    unsigned sh = i & 15;
    mix(a / (1u << sh));
    mix(a % (1u << sh));
    mix(a / 3u);
    mix(a % 3u);
    mix(a / 10u);
    mix(a % 10u);
    mix(a / 0xffffffffu);
    mix(a % 0x80000000u);
    mix(a / 0x80000001u);
    mix(a % 0xffffu);
  }
  return g_hash;
}

/* ---- 2: all comparison predicates for u8/u16/u32 + constant compares ---- */
static unsigned sec_cmp(void) {
  unsigned i;
  reset(0x22222222u);
  for (i = 0; i < 200; i++) {
    unsigned a = pick(), b = pick();
    unsigned char a8 = (unsigned char)a, b8 = (unsigned char)b;
    unsigned short a16 = (unsigned short)a, b16 = (unsigned short)b;
    /* unsigned lt/le/gt/ge/eq/ne on u32 */
    mix(a < b);
    mix(a <= b);
    mix(a > b);
    mix(a >= b);
    mix(a == b);
    mix(a != b);
    /* u8 */
    mix(a8 < b8);
    mix(a8 <= b8);
    mix(a8 > b8);
    mix(a8 >= b8);
    mix(a8 == b8);
    mix(a8 != b8);
    /* u16 */
    mix(a16 < b16);
    mix(a16 <= b16);
    mix(a16 > b16);
    mix(a16 >= b16);
    mix(a16 == b16);
    mix(a16 != b16);
    /* constant compares (immediate / fold paths) */
    mix(a < 100u);
    mix(a <= 7u);
    mix(a > 0xfffffff0u);
    mix(a >= 0x80000000u);
    mix(a < 0x80000001u);
    mix(a == 0xffffffffu);
    mix(a != 0x80000000u);
    mix(a == 0u);
    mix(a8 < 128);
    mix(a16 >= 0x8000u);
  }
  return g_hash;
}

/* ---- 3: shifts - u32/u64 logical left/right, runtime and const amounts,
 *         signed arithmetic right shift as the control ---- */
static unsigned sec_shift(void) {
  unsigned i;
  reset(0x33333333u);
  for (i = 0; i < 200; i++) {
    unsigned a = pick();
    unsigned long long a64 = ((unsigned long long)pick() << 32) | pick();
    unsigned n32 = next32() % 32; /* runtime amount, always < 32 */
    unsigned n64 = next32() % 64; /* runtime amount, always < 64 */
    mix(a << n32);
    mix(a >> n32);
    mix64(a64 << n64);
    mix64(a64 >> n64);
    /* fixed amounts: 0, 1, 31 for u32; 0, 1, 31, 32, 63 for u64 */
    mix(a << 0);
    mix(a >> 0);
    mix(a << 1);
    mix(a >> 1);
    mix(a << 31);
    mix(a >> 31);
    mix64(a64 << 32);
    mix64(a64 >> 32);
    mix64(a64 << 63);
    mix64(a64 >> 63);
    /* signed right shift control (both compilers: arithmetic) */
    mix((unsigned)((int)(a & 0x7fffffffu) >> n32));
    mix((unsigned)((int)(0x80000000u | (a & 0x7fffffffu)) >> n32));
    /* mask-then-shift idioms used by hand-written unsigned code */
    mix((a & 0xfu) << n32);
    mix((a >> n32) & 0x3fu);
  }
  return g_hash;
}

union fb {
  float f;
  unsigned u;
};
union db {
  double d;
  unsigned long long u;
};

/* ---- 4: conversions (zero/sign extend, truncate, int<->fp, bitcast) ---- */
static unsigned sec_conv(void) {
  unsigned i;
  reset(0x44444444u);
  for (i = 0; i < 200; i++) {
    unsigned a = pick();
    unsigned long long a64 = ((unsigned long long)pick() << 32) | pick();
    unsigned char a8 = (unsigned char)a;
    unsigned short a16 = (unsigned short)a;
    union fb uf;
    union db ud;
    /* u8/u16/u32 -> u64 (zero extend) and -> i64 */
    mix64((unsigned long long)a8);
    mix64((unsigned long long)a16);
    mix64((unsigned long long)a);
    mix64((long long)a);
    /* i8/i16 sign-extend controls */
    mix64((long long)(signed char)a8);
    mix64((long long)(short)a16);
    /* i64 -> u32/u16/u8 truncation */
    mix((unsigned)a64);
    mix((unsigned short)a64);
    mix((unsigned char)a64);
    mix((unsigned)(a64 >> 16));
    mix((unsigned short)(a64 >> 32));
    /* u32 <-> float (fcvt.s.wu / fcvt.wu.s) */
    uf.f = (float)a;
    mix(uf.u);
    {
      float f = (float)(a >> 1); /* [0, 2^31): (unsigned)f truncates exactly */
      mix((unsigned)f);
    }
    {
      float f = (float)a8; /* zext u8 -> i32 -> fcvt.s.wu */
      uf.f = f;
      mix(uf.u);
    }
    {
      float f = (float)a16;
      uf.f = f;
      mix(uf.u);
    }
    /* u32 <-> double (fcvt.d.wu / fcvt.wu.d) */
    ud.d = (double)a;
    mix64(ud.u);
    {
      double d = (double)(a >> 1); /* [0, 2^31) */
      mix((unsigned)d);
    }
    {
      double d = (double)(a | 0x80000000u); /* [2^31, 2^32), exact in f64 */
      mix((unsigned)d);
    }
    {
      double d = (double)(0xffffff00u - (a & 0xffu)); /* near 2^32, exact */
      mix((unsigned)d);
    }
    /* u64 -> f64 / f32, and f64 -> u64 in range */
    ud.d = (double)a64;
    mix64(ud.u);
    {
      float f = (float)a64;
      uf.f = f;
      mix(uf.u);
    }
    {
      unsigned long long v = 0xfffffffffffff800ull; /* exactly f64-representable */
      mix64((unsigned long long)(double)v);
    }
    /* i32 <-> u32 bitcast */
    {
      union {
        int i;
        unsigned u;
      } b;
      b.u = a;
      mix(b.i);
      mix((unsigned)b.i);
    }
    /* signed int <-> float controls in exact range */
    {
      int sv = (int)(a & 0x00ffffffu); /* < 2^24, exact in f32 */
      float f = (float)sv;
      uf.f = f;
      mix(uf.u);
      mix((unsigned)(int)f);
    }
  }
  return g_hash;
}

/* ---- 5: unsigned overflow builtins (result + overflow flag) ---- */
static unsigned sec_ovf(void) {
  unsigned i;
  reset(0x55555555u);
  for (i = 0; i < 200; i++) {
    unsigned a = pick(), b = pick();
    unsigned r = 0;
    int o;
    o = __builtin_add_overflow(a, b, &r);
    mix(r);
    mix((unsigned)o);
    o = __builtin_sub_overflow(a, b, &r);
    mix(r);
    mix((unsigned)o);
    o = __builtin_mul_overflow(a, b, &r);
    mix(r);
    mix((unsigned)o);
    {
      unsigned char r8 = 0;
      unsigned char x = (unsigned char)a, y = (unsigned char)b;
      o = __builtin_add_overflow(x, y, &r8);
      mix(r8);
      mix((unsigned)o);
      o = __builtin_sub_overflow(x, y, &r8);
      mix(r8);
      mix((unsigned)o);
      o = __builtin_mul_overflow(x, y, &r8);
      mix(r8);
      mix((unsigned)o);
    }
    {
      unsigned short r16 = 0;
      unsigned short x = (unsigned short)a, y = (unsigned short)b;
      o = __builtin_add_overflow(x, y, &r16);
      mix(r16);
      mix((unsigned)o);
      o = __builtin_sub_overflow(x, y, &r16);
      mix(r16);
      mix((unsigned)o);
      o = __builtin_mul_overflow(x, y, &r16);
      mix(r16);
      mix((unsigned)o);
    }
    /* overflow feeding a branch: the values must not be silently clamped */
    if (__builtin_add_overflow(a, b, &r)) mix(r ^ 0x5555aaaau);
    else mix(r);
  }
  return g_hash;
}

/* ---- 6: unsigned loads lbu/lhu/lwu from a byte buffer ---- */
static unsigned sec_load(void) {
  static unsigned buf[64]; /* 256 bytes, 4-byte aligned */
  unsigned char *bytes = (unsigned char *)buf;
  unsigned i;
  reset(0x66666666u);
  for (i = 0; i < 64; i++) buf[i] = next32();
  for (i = 0; i < 256; i++) {
    mix(bytes[i]);                        /* lbu */
    mix((unsigned)(signed char)bytes[i]); /* lb control */
  }
  for (i = 0; i + 2 <= 256; i += 2) {
    mix(*(unsigned short *)(bytes + i));           /* lhu */
    mix((unsigned)(short)*(short *)(bytes + i));   /* lh control */
  }
  for (i = 0; i + 4 <= 256; i += 4) {
    mix(*(unsigned *)(bytes + i));      /* lwu */
    mix((unsigned)*(int *)(bytes + i)); /* lw control */
  }
  /* unsigned loads feeding arithmetic must be zero-extended, not sign-extended */
  for (i = 0; i + 4 <= 256; i += 4) {
    unsigned v = *(unsigned *)(bytes + i);
    unsigned short h = *(unsigned short *)(bytes + i);
    mix(v / 3u);
    mix(v % 7u);
    mix(v >> 4);
    mix(v < 0x80000000u);
    mix(v + h);
    mix(v * h);
  }
  return g_hash;
}

/* ---- 7: mixed signed/unsigned arithmetic (C integer promotion rules) ---- */
static unsigned sec_mixed(void) {
  unsigned i;
  reset(0x77777777u);
  for (i = 0; i < 200; i++) {
    int s = (int)(next32() & 0x7fffffffu);
    unsigned u = pick();
    if (next32() & 1) s = -s; /* s != INT_MIN, so negation is defined */
    mix((unsigned)(s + u)); /* usual conversions -> unsigned */
    mix((unsigned)(s - u));
    mix((unsigned)(s * u));
    mix((unsigned)(s / (u | 1u))); /* unsigned division */
    mix((unsigned)(s % (u | 1u)));
    mix(s < u); /* unsigned comparison */
    mix(s >= u);
    mix(s == u);
    mix(s != u);
    mix((unsigned)s);
    mix64((unsigned long long)s + (unsigned long long)u);
    mix64((long long)s + (long long)(u & 0x7fffffffu));
    if (i == 0) {
      mix((unsigned)(-1 < 0u));
      mix((unsigned)(-1 > 0u));
      mix((unsigned)(-1 == 0u));
      mix(0u - 1u);
    }
    {
      unsigned char c = (unsigned char)u;
      unsigned short h = (unsigned short)s;
      mix(c + h); /* both promote to int */
      mix(c < h);
      mix((unsigned)c >= (unsigned)h);
      mix((unsigned char)(c + s));
    }
  }
  return g_hash;
}

/* ---- 8: canonical-form probes for W-suffix results ----
 * The backend assumes every i32 value lives in a register as sext32(v): it
 * emits no instruction for "sign_extend i32 -> i64" and uses slt/sltu on the
 * raw 64-bit register for i32 comparisons. A W-suffix result whose bit31 is
 * set MUST therefore have its upper 32 bits set too. These probes are
 * sensitive to a zero-extending simulator (and to any missing
 * canonicalisation in the selector): the same value read back through an i64
 * sign-extension or a signed compare changes.
 *
 * divuw only exposes the difference when the 32-bit quotient has bit31 set,
 * which (for a defined divisor) means divisor == 1; the volatile load below
 * keeps that a real divuw instead of letting the DAG fold x/1 to x. The
 * div-by-zero case (quotient 0xffffffff) is C UB and is covered at ISA level
 * by _tools/sim-wop-check.py. */
static volatile unsigned g_one = 1u;

__attribute__((noinline)) static unsigned udiv_rt(unsigned x, unsigned y) {
  return x / y;
}
__attribute__((noinline)) static unsigned urem_rt(unsigned x, unsigned y) {
  return x % y;
}

static unsigned sec_canon(void) {
  unsigned i;
  reset(0x88888888u);
  for (i = 0; i < 200; i++) {
    unsigned a = pick();
    unsigned b = pick();
    unsigned n = next32() % 32;
    unsigned hi = 0x80000000u | (a & 0x7fffffffu); /* bit31 always set */
    /* srlw: 32-bit logical right shift */
    {
      unsigned u = hi >> n;
      mix64((long long)(int)u); /* sext i32 -> i64: identity iff canonical */
      mix((unsigned)((int)u < 0));
      mix((unsigned)((int)u >= 0));
      unsigned u0 = hi >> 0;
      mix64((long long)(int)u0);
      mix((unsigned)((int)u0 > 0));
    }
    /* sllw: 32-bit left shift */
    {
      unsigned u = (hi >> 1) << 1; /* bit31 set after shift */
      mix64((long long)(int)u);
      mix((unsigned)((int)u < 0));
    }
    /* sraw stays sign-extended (control: this one was always correct) */
    {
      unsigned u = (unsigned)((int)hi >> 1);
      mix64((long long)(int)u);
      mix((unsigned)((int)u < 0));
    }
    /* divuw with a runtime divisor 1 -> quotient bit31 set */
    {
      unsigned u = udiv_rt(hi, g_one);
      mix64((long long)(int)u);
      mix((unsigned)((int)u < 0));
      unsigned u2 = udiv_rt(hi, (b | 2u)); /* quotient < 2^31 */
      mix64((long long)(int)u2);
    }
    /* remuw: bit31 of the remainder is set whenever x < d; the ranges are
     * deliberately not provable so that the real remuw survives -O2. */
    {
      unsigned d = next32() | 1u; /* unknown range, so remuw survives -O2 */
      unsigned x = (d & 0x7fffffffu) | 0x80000000u; /* bit31 set */
      unsigned u = urem_rt(x, d);
      mix((unsigned)((int)u < 0)); /* true when d > x */
      mix64((long long)(int)u);
    }
    /* fcvt.wu.d: result in [2^31, 2^32) */
    {
      double d = (double)hi;
      unsigned u = (unsigned)d;
      mix64((long long)(int)u);
      mix((unsigned)((int)u < 0));
    }
    /* fcvt.wu.s: result in [2^31, 2^32), exactly representable f32 */
    {
      unsigned hic = 0xffffff00u - (a & 0xffu);
      float f = (float)hic;
      unsigned u = (unsigned)f;
      mix64((long long)(int)u);
      mix((unsigned)((int)u < 0));
    }
  }
  return g_hash;
}
int main(void) {
  unsigned h = 0;
#if UINT_SECTION == 0 || UINT_SECTION == 1
  h ^= sec_arith() * 0x9e3779b9u;
#endif
#if UINT_SECTION == 0 || UINT_SECTION == 2
  h ^= sec_cmp() * 0x85ebca6bu;
#endif
#if UINT_SECTION == 0 || UINT_SECTION == 3
  h ^= sec_shift() * 0xc2b2ae35u;
#endif
#if UINT_SECTION == 0 || UINT_SECTION == 4
  h ^= sec_conv() * 0x27d4eb2fu;
#endif
#if UINT_SECTION == 0 || UINT_SECTION == 5
  h ^= sec_ovf() * 0x165667b1u;
#endif
#if UINT_SECTION == 0 || UINT_SECTION == 6
  h ^= sec_load() * 0xd3a2646cu;
#endif
#if UINT_SECTION == 0 || UINT_SECTION == 7
  h ^= sec_mixed() * 0xfd7046c5u;
#endif
#if UINT_SECTION == 0 || UINT_SECTION == 8
  h ^= sec_canon() * 0x9e3779b1u;
#endif
#ifdef NATIVE
  printf("%08x\n", h);
  return (int)(h & 0xff);
#else
  return (int)h;
#endif
}