define double @f(double %a) {
entry:
  %r = call double @llvm.sqrt.f64(double %a)
  ret double %r
}
declare double @llvm.sqrt.f64(double)
