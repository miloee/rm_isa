@g = global i32 0
define void @st(i32 %x) {
entry:
  store volatile i32 %x, ptr @g, align 4
  ret void
}
define i32 @ld() {
entry:
  %v = load volatile i32, ptr @g, align 4
  ret i32 %v
}
