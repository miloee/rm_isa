double fma_like(double a, double b, double c) { return a * b + c; }

int main(void) {
  double sum = 0.0;
  for (int i = 1; i <= 10; i++) sum += fma_like((double)i, 1.5, -(double)i * 0.25);
  int conv = (int)sum;
  double d = 3.75;
  int trunc = (int)d;
  unsigned long bits = (unsigned long)(d * 1024.0);
  return (conv + trunc + (int)(bits & 0x7f)) & 0x7f;
}
