define double @f(double %a, double %b) {
entry:
  %r = fadd double %a, %b
  ret double %r
}
