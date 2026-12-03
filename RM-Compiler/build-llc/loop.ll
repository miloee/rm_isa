define i64 @sum(i64 %n) {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i2, %loop ]
  %s = phi i64 [ 0, %entry ], [ %s2, %loop ]
  %i2 = add i64 %i, 1
  %s2 = add i64 %s, %i2
  %c = icmp slt i64 %i, %n
  br i1 %c, label %loop, label %exit
exit:
  ret i64 %s2
}
