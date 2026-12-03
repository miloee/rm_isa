extern long rm_write(long fd, const void *buf, long len);
extern void rm_exit(long code);

const char msg[] = "hello, RM userland!\n";

int main(void) {
  rm_write(1, msg, (long)sizeof(msg) - 1);
  return 0;
}
