/* M6：子串搜索工具（grep 雏形）——openat/read + libc strstr，打印行号与匹配行 */
extern long rm_openat(long dirfd, const char *path, long flags);
extern long rm_read(long fd, void *buf, long len);
extern long rm_close(long fd);
extern char *strstr(const char *hay, const char *needle);
extern void puts(const char *s);
extern void print_str(const char *s);
extern void print_int(long v);

#define MAXLINES 32
#define MAXLEN 96
static char linebuf[MAXLINES][MAXLEN];

int main(int argc, char **argv) {
  char buf[2048];
  long fd, n, i, nl = 0, hits = 0;
  const char *pat;
  if (argc < 3) return 1;
  fd = rm_openat(0, argv[1], 0);
  if (fd < 0) return 2;
  n = rm_read(fd, buf, sizeof(buf));
  rm_close(fd);
  if (n <= 0) return 3;
  pat = argv[2];
  i = 0;
  while (i < n && nl < MAXLINES) {
    long len = 0;
    while (i < n && buf[i] != '\n') {
      if (len < MAXLEN - 1) linebuf[nl][len++] = buf[i];
      i++;
    }
    linebuf[nl][len] = 0;
    nl++;
    if (i < n && buf[i] == '\n') i++;
  }
  for (i = 0; i < nl; i++) {
    if (strstr(linebuf[i], pat)) {
      hits++;
      print_int(i + 1);
      print_str(": ");
      puts(linebuf[i]);
    }
  }
  print_str("matches="); print_int(hits);
  puts("");
  return 0;
}
