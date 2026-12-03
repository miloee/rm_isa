/* M6：snprintf 格式化（%d/%ld/%x/%s/%c/宽度/补零）→ 缓冲 → puts 输出（va_list 转发测试） */
extern int snprintf(char *out, unsigned long cap, const char *fmt, ...);
extern void puts(const char *s);

int main(void) {
  char buf[128];
  int n;
  n = snprintf(buf, sizeof(buf), "val=%d tail=%s", 42, "ok");
  puts(buf);
  n += snprintf(buf, sizeof(buf), "hex=%04x char=%c num=%ld", 0x1f, 'Z', -1234L);
  puts(buf);
  snprintf(buf, 8, "%s", "truncate-me");
  puts(buf);
  return (int)(n & 0x7f);
}
