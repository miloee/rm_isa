int Ch;
int f1(int a, int b) {
  int x = (b ^ a) & 255;
  if (x == 0) { Ch = a; return 1; }
  return 0;
}
long test(void) { return f1(65,66)*10 + f1(66,66); }
