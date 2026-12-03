/* M6：文件读取 + 字数统计 + qsort 字符串排序（libc-lite + openat/read/close） */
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

static int cmp_str(const void *a, const void *b) {
  return strcmp(*(const char *const *)a, *(const char *const *)b);
}

#define MAXWORDS 32
static char words[MAXWORDS][16];
static const char *wptrs[MAXWORDS];

int main(int argc, char **argv) {
  char buf[1024];
  long fd, n, i;
  long chars = 0, lines = 0, nw = 0, wl = 0;
  if (argc < 2) return 1;
  fd = rm_openat(0, argv[1], 0);
  if (fd < 0) return 2;
  n = rm_read(fd, buf, sizeof(buf));
  rm_close(fd);
  if (n <= 0) return 3;
  for (i = 0; i < n; i++) {
    char c = buf[i];
    chars++;
    if (c == '\n') { lines++; }
    if (c == ' ' || c == '\n' || c == '\t') {
      if (wl > 0) {
        words[nw][wl] = 0;
        if (nw < MAXWORDS - 1) nw++;
        wl = 0;
      }
    } else if (wl < 15) {
      words[nw][wl++] = c;
    }
  }
  if (wl > 0) { words[nw][wl] = 0; nw++; }
  print_str("lines="); print_int(lines);
  print_str(" words="); print_int(nw);
  print_str(" chars="); print_int(chars);
  puts("");
  for (i = 0; i < nw; i++) wptrs[i] = words[i];
  qsort((void *)wptrs, (unsigned long)nw, sizeof(wptrs[0]), cmp_str);
  for (i = 0; i < nw; i++) puts(wptrs[i]);
  return 0;
}
