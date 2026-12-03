extern long rm_openat(long dirfd, const char *path, long flags);
extern long rm_read(long fd, void *buf, long len);
extern long rm_write(long fd, const void *buf, long len);
extern long rm_close(long fd);

int main(int argc, char **argv) {
  char buf[256];
  long fd;
  long n;
  if (argc < 2) return 1;
  fd = rm_openat(0, argv[1], 0);
  if (fd < 0) return 2;
  n = rm_read(fd, buf, 256);
  rm_close(fd);
  if (n > 0) rm_write(1, buf, n);
  return (int)(n & 0x7f);
}
