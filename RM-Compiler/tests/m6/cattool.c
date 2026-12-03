/* M6：多文件拼接（cat 雏形）——循环 openat/read/close 每个 argv 文件 */
extern long rm_openat(long dirfd, const char *path, long flags);
extern long rm_read(long fd, void *buf, long len);
extern long rm_close(long fd);
extern long rm_write(long fd, const void *buf, long len);

int main(int argc, char **argv) {
  char buf[512];
  long i, fd, n;
  if (argc < 2) return 1;
  for (i = 1; i < argc; i++) {
    fd = rm_openat(0, argv[i], 0);
    if (fd < 0) return 2;
    while ((n = rm_read(fd, buf, sizeof(buf))) > 0)
      rm_write(1, buf, n);
    rm_close(fd);
  }
  return 0;
}
