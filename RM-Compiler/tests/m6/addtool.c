/* M6：argv 数字解析（strtol）+ 十进制/十六进制输出 */
extern long strtol(const char *s, char **end, int base);
extern void puts(const char *s);
extern void print_str(const char *s);
extern void print_int(long v);
extern void print_hex(unsigned long v);

int main(int argc, char **argv) {
  long a, b, sum;
  if (argc < 3) return 1;
  a = strtol(argv[1], (char **)0, 0);
  b = strtol(argv[2], (char **)0, 0);
  sum = a + b;
  print_str("a="); print_int(a);
  print_str(" b="); print_int(b);
  print_str(" sum="); print_int(sum);
  print_str(" hex="); print_hex((unsigned long)sum);
  puts("");
  return 0;
}
