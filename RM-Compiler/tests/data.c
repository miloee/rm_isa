long g = 42;
char msg[] = "hello";
struct P { long a; int b; int c; };
long use_struct(struct P *p) { return p->a + p->b + p->c; }
long pick(long x) {
  switch (x) { case 0: return 10; case 1: return 20; case 2: return 30; default: return 99; }
}
long gl(void) { return g; }
long mlen(void) { long n = 0; while (msg[n]) n++; return n; }
char getc2(long i) { return msg[i]; }
