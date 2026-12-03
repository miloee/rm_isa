define double @f(double %a, double %b) {
entry:
  %r = call double @llvm.minnum.f64(double %a, double %b)
  ret double %r
}
declare double @llvm.minnum.f64(double, double)
