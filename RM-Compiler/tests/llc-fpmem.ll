define double @f(double %a) {
entry:
  %p = alloca double, align 8
  store double %a, ptr %p, align 8
  %r = load double, ptr %p, align 8
  ret double %r
}
