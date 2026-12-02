char *strcpy(char *d, const char *s);
int strcmp(const char *a, const char *b);
long test(void) {
  char a[31], b[31];
  strcpy(a, "DHRYSTONE PROGRAM, 1'ST STRING");
  strcpy(b, "DHRYSTONE PROGRAM, 2'ND STRING");
  return a[2] * 1000 + b[3];
}
long test2(void) {
  char a[8];
  strcpy(a, "AB");
  return a[0]*10 + a[1];
}
