extern long rm_read(long fd, void *buf, long len);
extern long rm_write(long fd, const void *buf, long len);

int main(void) {
  char buf[128];
  long n = rm_read(0, buf, 128);
  if (n > 0) rm_write(1, buf, n);
  return n > 0 ? (int)(n & 0x7f) : 0;
}
