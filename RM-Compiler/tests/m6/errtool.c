/* M6：错误路径（open 不存在的文件、缺参数、短读）与正常路径 */
extern long rm_openat(long dirfd, const char *path, long flags);
extern long rm_read(long fd, void *buf, long len);
extern long rm_close(long fd);
extern void puts(const char *s);
extern void print_str(const char *s);
extern void print_int(long v);

int main(int argc, char **argv) {
  char buf[64];
  long fd, n;
  if (argc < 2) {
    puts("noargs");
    return 1;
  }
  fd = rm_openat(0, argv[1], 0);
  if (fd < 0) {
    print_str("openfail ok fd<0");
    puts("");
    return 2;
  }
  n = rm_read(fd, buf, sizeof(buf));
  rm_close(fd);
  print_str("read="); print_int(n);
  puts("");
  return 0;
}
