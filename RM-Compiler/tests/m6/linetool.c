/* M6：按行读取 + qsort 行排序 + 去重统计（openat/read + libc qsort/strcmp/strcpy） */
extern long rm_openat(long dirfd, const char *path, long flags);
extern long rm_read(long fd, void *buf, long len);
extern long rm_close(long fd);
extern void qsort(void *base, unsigned long n, unsigned long sz,
                  int (*cmp)(const void *, const void *));
extern int strcmp(const char *a, const char *b);
extern char *strcpy(char *d, const char *s);
extern void puts(const char *s);
extern void print_str(const char *s);
extern void print_int(long v);

#define MAXLINES 32
#define MAXLEN 64
static char linebuf[MAXLINES][MAXLEN];
static const char *lptrs[MAXLINES];

static int cmp_str(const void *a, const void *b) {
  return strcmp(*(const char *const *)a, *(const char *const *)b);
}

int main(int argc, char **argv) {
  char buf[2048];
  long fd, n, i, nl = 0, uniq = 0;
  if (argc < 2) return 1;
  fd = rm_openat(0, argv[1], 0);
  if (fd < 0) return 2;
  n = rm_read(fd, buf, sizeof(buf));
  rm_close(fd);
  if (n <= 0) return 3;
  i = 0;
  while (i < n && nl < MAXLINES) {
    long len = 0;
    while (i < n && buf[i] != '\n') {
      if (len < MAXLEN - 1) linebuf[nl][len++] = buf[i];
      i++;
    }
    linebuf[nl][len] = 0;
    if (len > 0) { lptrs[nl] = linebuf[nl]; nl++; }
    if (i < n && buf[i] == '\n') i++;
  }
  qsort((void *)lptrs, (unsigned long)nl, sizeof(lptrs[0]), cmp_str);
  for (i = 0; i < nl; i++) {
    if (i == 0 || strcmp(lptrs[i], lptrs[i - 1]) != 0) {
      puts(lptrs[i]);
      uniq++;
    }
  }
  print_str("lines="); print_int(nl);
  print_str(" uniq="); print_int(uniq);
  puts("");
  return 0;
}
