extern int ext_f(short s, unsigned short u, signed char c, unsigned char b);
int use(short s, unsigned short u, signed char c, unsigned char b) {
  return s * 3 + u * 5 + c * 7 + b * 11;
}
int ext_f(short s, unsigned short u, signed char c, unsigned char b) {
  return use(s, u, c, b);
}
int main(void) {
  int r = ext_f(-5, 40000, -7, 200);
  r += use(-3, 30000, -2, 250);
  return r & 0x7f;
}
