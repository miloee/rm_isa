define float @f(half %a) {
entry:
  %r = fpext half %a to float
  ret float %r
}
