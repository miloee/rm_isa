double clampmix(double d) {
  double out = 0.0;
  for (int k = 0; k < 7; k++) {
    out = out * 1.5 + d - (double)k;
    if (out > 1000.0) out = out / 3.0;
    else if (out < -50.0) out = -out;
  }
  return out;
}
int main(void) {
  double a = clampmix(3.25);
  double b = clampmix(-2.5);
  int r = (int)a + (int)b;
  unsigned long bits = (unsigned long)(a * 64.0);
  return (r + (int)(bits & 0x3f)) & 0x7f;
}
