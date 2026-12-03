define double @f(double %a) {
entry:
  %r = call double @llvm.fabs.f64(double %a)
  ret double %r
}
declare double @llvm.fabs.f64(double)
