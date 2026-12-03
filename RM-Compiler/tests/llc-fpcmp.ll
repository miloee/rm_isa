define i64 @f(double %a, double %b) {
entry:
  %c = fcmp olt double %a, %b
  %z = zext i1 %c to i64
  ret i64 %z
}
