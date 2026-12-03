define i64 @callee(i64 %x) {
  %r = mul i64 %x, 2
  ret i64 %r
}

define i64 @caller(i64 %x) {
  %r = call i64 @callee(i64 %x)
  %s = add i64 %r, 1
  ret i64 %s
}
