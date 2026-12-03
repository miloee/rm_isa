define float @f(float %a, float %b) {
entry:
  %r = fadd float %a, %b
  ret float %r
}
