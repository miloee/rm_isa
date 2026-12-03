__attribute__((noinline)) int g0(int x) { return x * 2 + 0; }
__attribute__((noinline)) int g1(int x) { return x * 3 + 5; }
__attribute__((noinline)) int g2(int x) { return x * 4 + 10; }
__attribute__((noinline)) int g3(int x) { return x * 5 + 15; }
__attribute__((noinline)) int g4(int x) { return x * 6 + 20; }
__attribute__((noinline)) int g5(int x) { return x * 7 + 25; }
__attribute__((noinline)) int g6(int x) { return x * 8 + 30; }
__attribute__((noinline)) int g7(int x) { return x * 9 + 35; }
__attribute__((noinline)) int g8(int x) { return x * 10 + 40; }
__attribute__((noinline)) int g9(int x) { return x * 11 + 45; }
__attribute__((noinline)) int g10(int x) { return x * 12 + 50; }
__attribute__((noinline)) int g11(int x) { return x * 13 + 55; }
__attribute__((noinline)) int g12(int x) { return x * 14 + 60; }
__attribute__((noinline)) int g13(int x) { return x * 15 + 65; }
__attribute__((noinline)) int g14(int x) { return x * 16 + 70; }
__attribute__((noinline)) int g15(int x) { return x * 17 + 75; }
int run_switch(int x) {
  switch (x) {
  case 0: return g0(x);
  case 1: return g1(x);
  case 2: return g2(x);
  case 3: return g3(x);
  case 4: return g4(x);
  case 5: return g5(x);
  case 6: return g6(x);
  case 7: return g7(x);
  case 8: return g8(x);
  case 9: return g9(x);
  case 10: return g10(x);
  case 11: return g11(x);
  case 12: return g12(x);
  case 13: return g13(x);
  case 14: return g14(x);
  case 15: return g15(x);
  default: return -1;
  }
}
int main(void) { int s = 0; for (int i = -2; i < 20; i++) s += run_switch(i); return s & 0x7f; }
