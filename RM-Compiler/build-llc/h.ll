define void @h(i64 %a) { %c = icmp eq i64 %a, 0
 br i1 %c, label %x, label %y
x:
 ret void
y:
 ret void
}
