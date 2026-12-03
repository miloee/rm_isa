define bfloat @f(bfloat %a, bfloat %b) {
entry:
  %r = fadd bfloat %a, %b
  ret bfloat %r
}
