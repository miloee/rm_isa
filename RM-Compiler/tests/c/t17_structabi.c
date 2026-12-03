struct pair { unsigned long a, b; };
struct triple { unsigned long a, b, c; };
struct fp2 { double x, y; };

struct pair makepair(unsigned long x) { struct pair p; p.a = x + 3; p.b = x * 5; return p; }
unsigned long addpair(struct pair p, unsigned long k) { return p.a + p.b * 2 + k; }
struct triple maketriple(unsigned long x) {
  struct triple t; t.a = x; t.b = x * 7; t.c = x ^ 0x55; return t;
}
unsigned long usetriple(struct triple t) { return t.a + 3 * t.b + 5 * t.c; }
struct fp2 makefp2(double x) { struct fp2 r; r.x = x * 2.5; r.y = x - 1.5; return r; }
double usefp2(struct fp2 v) { return v.x + v.y * 3.0; }

int main(void) {
  struct pair p = makepair(11);
  unsigned long r = addpair(p, 7);
  struct triple t = maketriple(6);
  r += usetriple(t);
  struct pair q = makepair(r & 0xff);
  r ^= addpair(q, 1);
  struct fp2 f = makefp2((double)(r & 0x3f));
  r += (unsigned long)(usefp2(f) * 16.0 + 1000.0);  /* 保证非负，避免 double->unsigned 的 UB */
  return (int)(r & 0x7f);
}
