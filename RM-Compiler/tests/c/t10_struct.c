struct point { int x, y; };
struct rect { struct point a, b; };

struct point add(struct point p, struct point q) {
  struct point r;
  r.x = p.x + q.x;
  r.y = p.y + q.y;
  return r;
}

int main(void) {
  struct rect rs[4];
  struct point acc = {0, 0};
  for (int i = 0; i < 4; i++) {
    rs[i].a.x = i;
    rs[i].a.y = i * 2;
    rs[i].b.x = i + 1;
    rs[i].b.y = i * 3;
  }
  for (int i = 0; i < 4; i++) {
    struct point t = add(rs[i].a, rs[i].b);
    acc = add(acc, t);
  }
  struct point copy = acc;
  return (copy.x * 3 + copy.y) & 0x7f;
}
