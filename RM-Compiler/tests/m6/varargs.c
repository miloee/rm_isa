/* M6 验收：栈参数 + 变参函数（printf 风格）。
 *
 * 编译链：clang -O0 -fno-builtin -S -emit-llvm -> llc -mtriple=rm -filetype=obj
 * 链接：  ld.lld -m elf64rm -T _tools/m6/rm-flat.ld
 * 运行：  rmsim 与 spike-rm 的 --image/--syscall，两边输出与退出码必须一致。
 */
typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, ty) __builtin_va_arg(ap, ty)
#define va_end(ap) __builtin_va_end(ap)

extern void puts(const char *);
extern void print_str(const char *);
extern void print_int(long);
extern void print_hex(unsigned long);
extern void rm_printf(const char *fmt, ...);

/* 11 个 long 参数：前 8 个走 r21..r28，后 3 个走栈（sp+0, sp+8, sp+16）。 */
long sum11(long a, long b, long c, long d, long e, long f, long g, long h,
           long i, long j, long k) {
  return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h + 9 * i +
         10 * j + 11 * k;
}

/* 10 个 int 参数（实参被提升为 i64 槽）：前 8 个走寄存器，后 2 个走栈。 */
long mix10(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j) {
  return (long)a - b + c - d + e - f + g - h + i - j;
}

/* 混合宽度栈参数：9 个参数，第 9 个是指针，位于 sp+0。 */
long ptr_arg(const char *s, long a, long b, long c, long d, long e, long f,
             long g, const char *t) {
  long n = 0;
  long m = 0;
  while (s[n]) n++;
  (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g;
  while (t[m]) m++;
  return n * 100 + m;   /* 3 * 100 + 4 = 304 */
}

/* 3 个命名参数 + 5 个可变参数：游标从第 4 个参数寄存器开始。 */
long vsum3(long base, long n, long step, ...) {
  va_list ap;
  long s = base;
  va_start(ap, step);
  for (long i = 0; i < n; i++) s += va_arg(ap, long) * step;
  va_end(ap);
  return s;
}

/* 8 个命名参数：参数寄存器全部被命名参数占用 -> 可变参数全部在栈上，
 * va_list 游标直接指向调用者的第一个栈变参。 */
long vsum8(long a1, long a2, long a3, long a4, long a5, long a6, long a7,
           long n, ...) {
  va_list ap;
  long s = a1 + a2 + a3 + a4 + a5 + a6 + a7;
  va_start(ap, n);
  for (long i = 0; i < n; i++) s += va_arg(ap, long);
  va_end(ap);
  return s;
}

/* 9 个命名参数：n 自己已经在栈上（sp+0），第一个可变参数在 sp+8。 */
long vsum9(long a1, long a2, long a3, long a4, long a5, long a6, long a7,
           long a8, long n, ...) {
  va_list ap;
  long s = a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + n;
  va_start(ap, n);
  for (long i = 0; i < n - 2; i++) s += va_arg(ap, long);
  va_end(ap);
  return s;
}

/* 可变参数里混用 int / char* / long：检查 8 字节槽与 4 字节读回。 */
long mix_vararg(long n, ...) {
  va_list ap;
  long s = n;
  va_start(ap, n);
  long a = va_arg(ap, int);
  long b = va_arg(ap, long);
  char *p = va_arg(ap, char *);
  long c = va_arg(ap, int);
  while (*p) { s += *p; p++; }
  va_end(ap);
  return s + a + b + c;
}

/* 可变参数里混用 double：FP 值同样走统一寄存器 -> 8 字节槽，
 * va_arg 游标移动方式与整数完全一样（位型见下）。 */
long dmix(long n, ...) {
  va_list ap;
  union { double d; long l; } u;
  va_start(ap, n);
  u.d = va_arg(ap, double);
  long l = va_arg(ap, long);
  va_end(ap);
  return u.l + l;
}

int main(void) {
  puts("M6 varargs: begin");

  print_str("sum11 = ");
  print_int(sum11(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11));   /* 506 */
  print_str("\n");

  print_str("mix10 = ");
  print_int(mix10(1, 2, 3, 4, 5, 6, 7, 8, 9, 10));       /* -5 */
  print_str("\n");

  print_str("ptr_arg = ");
  print_int(ptr_arg("abc", 1, 2, 3, 4, 5, 6, 7, "wxyz")); /* 304 */
  print_str("\n");

  print_str("vsum3 = ");
  print_int(vsum3(1000, 3, 2, 100, 10, 1));               /* 1222 */
  print_str("\n");

  print_str("vsum8 = ");
  print_int(vsum8(1, 2, 3, 4, 5, 6, 7, 4, 10, 20, 30, 40)); /* 128 */
  print_str("\n");

  print_str("vsum9 = ");
  print_int(vsum9(1, 2, 3, 4, 5, 6, 7, 8, 4, 100, 200, 300)); /* 340 */
  print_str("\n");

  print_str("mix_vararg = ");
  print_int(mix_vararg(0, -7, 1000, "RM", 5));  /* 0 + 82+77 - 7 + 1000 + 5 = 1157 */
  print_str("\n");

  /* 1.5 的位型 0x3ff8000000000000，加上后面的 long 100 -> 0x3ff8000000000064 */
  print_str("dmix = ");
  print_hex((unsigned long)dmix(0, 1.5, 100));
  print_str("\n");

  rm_printf("fmt: %d %x %s %c\n", -42, 0xbeef, "RM", 'Z');
  rm_printf("long: %ld %lx %lu\n", -1234567890123L, 0xdeadbeefcafeL,
            18446744073709551615UL);
  rm_printf("regs->stack: %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld\n",
            11, 22, 33, 44, 55, 66, 77, 88, 99, 110, 121);
  rm_printf("mix: %d %s %c %lx %d %s %ld %d %x %c %d\n", 1, "two", '3',
            0x4L, 5, "six", 7L, 8, 0x9, 'a', 11);
  rm_printf("percent: 100%% done\n");

  puts("M6 varargs: end");
  return 0;
}