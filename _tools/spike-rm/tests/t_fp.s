# t_fp.s - FP 冒烟测试：s 算术/转换/比较/fclass/FMA、h 往返、d 访存
.text
_start:
  la    r10, _fpconsts     # 0x10000
  lw    f5, 0(r10)         # 1.5f
  fadd.s f6, f5, f5        # 3.0
  lw    f7, 4(r10)         # 2.25f
  fadd.s f8, f6, f7        # 5.25
  fcvt.d.s f9, f8          # 5.25 (f64)
  la    r11, _buf
  fsd   f9, 0(r11)
  fld   f12, 0(r11)        # 读回 5.25f
  feq.s r12, f8, f8        # 1
  fcvt.w.s r13, f8         # 5（截断）
  fclass.s r14, f8         # 64（正规格数）
  fcvt.h.s f15, f8
  fcvt.s.h f16, f15        # 5.25 往返
  feq.s r17, f16, f8       # 1
  fmul.s f18, f8, f8       # 27.5625
  fsqrt.s f19, f18         # 5.25
  feq.s r20, f19, f8       # 1
  lw    f29, 8(r10)        # 2.0f
  fmadd.s f21, f29, f29    # f21 = f21 + 2.0*2.0 = 4.0
  lw    f30, 12(r10)       # 0.5f
  fmsub.s f31, f30, f30    # f31 = f31 - 0.5*0.5
  add   r21, r13, r12      # 5+1 = 6
  ecall                    # 退出码 = 6
.data
_fpconsts:
  .word 0x3FC00000
  .word 0x40100000
  .word 0x40000000
  .word 0x3F000000
_buf: .zero 32
