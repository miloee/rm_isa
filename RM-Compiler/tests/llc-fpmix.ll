define double @f(double %a, double %b) {
entry:
  %mul = fmul double %a, %b
  %div = fdiv double %a, %b
  %sum = fadd double %mul, %div
  ret double %sum
}
