unsigned long mix(unsigned long x, unsigned long y) {
  unsigned long r = x ^ (y << 7);
  r = (r << 13) | (r >> 51);
  r *= 0x9E3779B97F4A7C15UL;
  r ^= r >> 29;
  return r;
}

int main(void) {
  unsigned long h = 0;
  for (int i = 0; i < 16; i++) h = mix(h + (unsigned long)i, (unsigned long)(i * 7 + 1));
  int s = 0;
  for (int i = 0; i < 8; i++) s += (int)((h >> (i * 8)) & 0xff);
  int n = 1234567;
  s += (int)(n / 37) & 0xff;
  s += (int)(n % 37);
  return s & 0x7f;
}
