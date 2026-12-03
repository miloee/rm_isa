define i64 @memtest(ptr %p, i64 %v) {
  store i64 %v, ptr %p
  %r = load i64, ptr %p
  ret i64 %r
}
