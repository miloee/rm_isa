define half @f(half %a, half %b) {
entry:
  %r = fadd half %a, %b
  ret half %r
}
