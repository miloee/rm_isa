define half @f(float %a) {
entry:
  %r = fptrunc float %a to half
  ret half %r
}
