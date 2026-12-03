int pick(int x, int a, int b) { return x < 10 ? a : b; }
unsigned upick(unsigned x, unsigned a, unsigned b) { return x < 10 ? a : b; }
double dpick(double x, double a, double b) { return x < 10 ? a : b; }

int main(void) {
  int r = 0;
  r += pick(5, 1, 2);
  r += pick(50, 1, 2) * 10;
  r += (int)upick(5U, 3U, 4U) * 100;
  r += (int)upick(50U, 3U, 4U) * 1000;
  r += (int)dpick(5.0, 5.0, 6.0) * 10;
  return r & 0x7f;
}
