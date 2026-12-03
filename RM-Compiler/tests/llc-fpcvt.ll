define i64 @f(i64 %x) {
entry:
  %d = sitofp i64 %x to double
  %r = fptosi double %d to i64
  ret i64 %r
}
