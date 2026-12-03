int g = 3;
int add(int a, int b) {
  int s = a + b;
  return s + g;
}
int main(void) {
  int x = add(1, 2);
  return x;
}
