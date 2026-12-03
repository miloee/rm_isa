extern long rm_write(long fd, const void *buf, long len);

int main(int argc, char **argv) {
  const char *s;
  long n;
  if (argc > 1) {
    s = argv[1];
    n = 0;
    while (s[n] != 0) n++;
    rm_write(1, s, n);
    rm_write(1, "\n", 1);
  }
  return argc;
}
