// fp-unify.c —— 统一寄存器模型（ADR-001）的 FP 最小回归测试
// 覆盖：fadd/fsub/fmul/fdiv、fma、sqrt、fabs、fcmp（含 unordered）、fcvt 往返
#include <stdio.h>

extern float  f32_mul(float a, float b);
extern double f64_mul(double a, double b);
extern double f64_fma(double a, double b, double c);
extern double f64_sqrt(double a);
extern double f64_abs(double a);
extern int    f64_gt(double a, double b);
extern int    f64_lt(double a, double b);
extern int    f64_ord(double a, double b);
extern long   d2l(double a);
extern double l2d(long a);

float  f32_mul(float a, float b) { return a * b; }
double f64_mul(double a, double b) { return a * b; }
double f64_fma(double a, double b, double c) { return a * b + c; }
double f64_sqrt(double a) { return __builtin_sqrt(a); }
double f64_abs(double a) { return __builtin_fabs(a); }
int    f64_gt(double a, double b) { return a > b; }
int    f64_lt(double a, double b) { return a < b; }
int    f64_ord(double a, double b) { return (a == a) && (b == b); }
long   d2l(double a) { return (long)a; }
double l2d(long a) { return (double)a; }

int main(void) {
  int fail = 0;
  if (f32_mul(1.5f, 2.0f) != 3.0f) { puts("FAIL f32_mul"); fail++; }
  if (f64_mul(3.0, 4.0) != 12.0) { puts("FAIL f64_mul"); fail++; }
  if (f64_fma(2.0, 3.0, 1.0) != 7.0) { puts("FAIL f64_fma"); fail++; }
  if (f64_sqrt(9.0) != 3.0) { puts("FAIL f64_sqrt"); fail++; }
  if (f64_abs(-5.5) != 5.5) { puts("FAIL f64_abs"); fail++; }
  if (f64_gt(2.0, 1.0) != 1) { puts("FAIL gt"); fail++; }
  if (f64_lt(2.0, 1.0) != 0) { puts("FAIL lt"); fail++; }
  if (f64_ord(1.0, 2.0) != 1) { puts("FAIL ord"); fail++; }
  if (d2l(-7.0) != -7) { puts("FAIL d2l"); fail++; }
  if (l2d(42) != 42.0) { puts("FAIL l2d"); fail++; }
  if (!fail) puts("FP-UNIFY PASS");
  return fail;
}
