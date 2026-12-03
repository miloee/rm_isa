@value = global i32 0
define i32 @store(i32 %x) {
entry:
  store i32 %x, ptr @value, align 4
  %v = load i32, ptr @value, align 4
  ret i32 %v
}
define i32 @store_ret(i32 %x) {
entry:
  store i32 %x, ptr @value, align 4
  ret i32 7
}
