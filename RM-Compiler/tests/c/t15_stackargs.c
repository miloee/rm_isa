unsigned long sum10(unsigned long a, unsigned long b, unsigned long c,
                     unsigned long d, unsigned long e, unsigned long f,
                     unsigned long g, unsigned long h, unsigned long i,
                     unsigned long j) {
  return a + 2*b + 3*c + 4*d + 5*e + 6*f + 7*g + 8*h + 9*i + 10*j;
}
int main(void) {
  unsigned long s = sum10(1, 2, 3, 4, 5, 6, 7, 8, 9, 10);
  return (int)(s & 0x7f);
}
