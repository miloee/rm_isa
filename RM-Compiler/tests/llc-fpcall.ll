define double @g(double %a, double %b) {
entry:
  %r = fadd double %a, %b
  ret double %r
}
define double @f(double %a, double %b) {
entry:
  %r = call double @g(double %a, double %b)
  ret double %r
}
