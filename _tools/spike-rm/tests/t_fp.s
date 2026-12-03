; t_fp.s - FP 冒烟测试：s 算术/转换/比较/fclass/FMA、h 往返、d 访存
.text
_start:
  li    r5, 0
  lu12i r5, 0x3FC00        ; 1.5f 位型
  fadd.s f6, f5, f5        ; 3.0
  lu12i r7, 0x40100        ; 2.25f
  fadd.s f8, f6, f7        ; 5.25
  fcvt.d.s f9, f8          ; 5.25 (f64)
  la    r10, _buf
  fsd   f9, 0(r10)
  fld   f11, 0(r10)        ; 读回 5.25f
  feq.s r12, f8, f8        ; 1
  fcvt.w.s r13, f8         ; 5（截断）
  fclass.s r14, f8         ; 64（正规格数）
  fcvt.h.s f15, f8
  fcvt.s.h f16, f15        ; 5.25 往返
  feq.s r17, f16, f8       ; 1
  fmul.s f18, f8, f8       ; 27.5625
  fsqrt.s f19, f18         ; 5.25
  feq.s r20, f19, f8       ; 1
  lu12i r30, 0x40000       ; 2.0f
  fma.s f21, f30, f30, f20 ; 两地址 FMA 形式在 RM 里是 fma rd+=rs1*rs2
  li    r21, 0
  add   r21, r13, r12      ; 5+1 = 6
  ecall                    ; 退出码 = 6
.data
_buf: .zero 32
