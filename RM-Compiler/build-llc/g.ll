define i64 @g(i64 %a) {
  %c = icmp slt i64 %a, 0
  br i1 %c, label %neg, label %pos
neg:
  ret i64 -1
pos:
  ret i64 1
}
