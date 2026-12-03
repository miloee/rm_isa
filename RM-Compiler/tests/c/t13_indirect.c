int add2(int a, int b) { return a + b; }
int sub2(int a, int b) { return a - b; }
int mul2(int a, int b) { return a * b; }

typedef int (*binop)(int, int);

static binop ops[3] = { add2, sub2, mul2 };

int apply(int idx, int a, int b) { return ops[idx](a, b); }

int main(void) {
  int r = 0;
  for (int i = 0; i < 3; i++) r += apply(i, 7, 3) * (i + 1);
  return r & 0x7f;
}
