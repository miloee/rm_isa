define i64 @ld(ptr %p) { %v = load i64, ptr %p
 ret i64 %v }
define void @st(ptr %p, i64 %v) { store i64 %v, ptr %p
 ret void }
