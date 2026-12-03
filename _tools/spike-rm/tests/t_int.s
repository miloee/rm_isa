; t_int.s - 整数/访存/调用冒烟测试（rmsim 与 spike-rm 对比用）
.text
_start:
  li    r21, 0
  li    r22, 1
  li    r23, 11
loop:
  add   r21, r21, r22
  addi  r22, r22, 1
  blt   r22, r23, loop     ; r21 = 55
  la    r10, _buf
  sd    r21, 0(r10)
  ld    r11, 0(r10)        ; r11 = 55
  call  fn                 ; r20 = 62
  slli  r24, r22, 3        ; 12*8 = 96
  srai  r25, r24, 1        ; 48
  andi  r26, r25, 0x3f     ; 48
  ecall                    ; 退出码 = r21 & 0xff = 55
fn:
  addi  r20, r11, 7
  ret
.data
_buf: .zero 16
