.data
.str:
  .byte 70, 65, 73, 76, 32, 102, 51, 50, 95, 109, 117, 108, 0
.str.1:
  .byte 70, 65, 73, 76, 32, 102, 54, 52, 95, 109, 117, 108, 0
.str.2:
  .byte 70, 65, 73, 76, 32, 102, 54, 52, 95, 102, 109, 97, 0
.str.3:
  .byte 70, 65, 73, 76, 32, 102, 54, 52, 95, 115, 113, 114, 116, 0
.str.4:
  .byte 70, 65, 73, 76, 32, 102, 54, 52, 95, 97, 98, 115, 0
.str.5:
  .byte 70, 65, 73, 76, 32, 103, 116, 0
.str.6:
  .byte 70, 65, 73, 76, 32, 108, 116, 0
.str.7:
  .byte 70, 65, 73, 76, 32, 111, 114, 100, 0
.str.8:
  .byte 70, 65, 73, 76, 32, 100, 50, 108, 0
.str.9:
  .byte 70, 65, 73, 76, 32, 108, 50, 100, 0
.str.10:
  .byte 70, 80, 45, 85, 78, 73, 70, 89, 32, 80, 65, 83, 83, 0
.text
f32_mul:
  addi  sp, sp, -96
  sd    r21, 24(sp)
  sd    r22, 32(sp)
.Lf32_mul_entry:
  addi  r29, sp, 0
  sd    r29, 40(sp)
  addi  r29, sp, 8
  sd    r29, 48(sp)
  ld    r29, 24(sp)
  ld    r30, 40(sp)
  sd    r29, 0(r30)
  ld    r29, 32(sp)
  ld    r30, 48(sp)
  sd    r29, 0(r30)
  ld    r29, 40(sp)
  ld    r30, 0(r29)
  sd    r30, 56(sp)
  ld    r29, 48(sp)
  ld    r30, 0(r29)
  sd    r30, 64(sp)
  ld    r29, 56(sp)
  fmv.d.x f1, r29
  ld    r30, 64(sp)
  fmv.d.x f2, r30
  fmul.d f3, f1, f2
  fmv.x.d r31, f3
  sd    r31, 72(sp)
  ld    r21, 72(sp)
  b     .Lf32_mul_epi
.Lf32_mul_epi:
  addi  sp, sp, 96
  jr    ra, 0
f64_mul:
  addi  sp, sp, -96
  sd    r21, 24(sp)
  sd    r22, 32(sp)
.Lf64_mul_entry:
  addi  r29, sp, 0
  sd    r29, 40(sp)
  addi  r29, sp, 8
  sd    r29, 48(sp)
  ld    r29, 24(sp)
  ld    r30, 40(sp)
  sd    r29, 0(r30)
  ld    r29, 32(sp)
  ld    r30, 48(sp)
  sd    r29, 0(r30)
  ld    r29, 40(sp)
  ld    r30, 0(r29)
  sd    r30, 56(sp)
  ld    r29, 48(sp)
  ld    r30, 0(r29)
  sd    r30, 64(sp)
  ld    r29, 56(sp)
  fmv.d.x f1, r29
  ld    r30, 64(sp)
  fmv.d.x f2, r30
  fmul.d f3, f1, f2
  fmv.x.d r31, f3
  sd    r31, 72(sp)
  ld    r21, 72(sp)
  b     .Lf64_mul_epi
.Lf64_mul_epi:
  addi  sp, sp, 96
  jr    ra, 0
f64_fma:
  addi  sp, sp, -128
  sd    r21, 32(sp)
  sd    r22, 40(sp)
  sd    r23, 48(sp)
.Lf64_fma_entry:
  addi  r29, sp, 0
  sd    r29, 56(sp)
  addi  r29, sp, 8
  sd    r29, 64(sp)
  addi  r29, sp, 16
  sd    r29, 72(sp)
  ld    r29, 32(sp)
  ld    r30, 56(sp)
  sd    r29, 0(r30)
  ld    r29, 40(sp)
  ld    r30, 64(sp)
  sd    r29, 0(r30)
  ld    r29, 48(sp)
  ld    r30, 72(sp)
  sd    r29, 0(r30)
  ld    r29, 56(sp)
  ld    r30, 0(r29)
  sd    r30, 80(sp)
  ld    r29, 64(sp)
  ld    r30, 0(r29)
  sd    r30, 88(sp)
  ld    r29, 72(sp)
  ld    r30, 0(r29)
  sd    r30, 96(sp)
  ld    r29, 80(sp)
  fmv.d.x f1, r29
  ld    r30, 88(sp)
  fmv.d.x f2, r30
  ld    r31, 96(sp)
  fmv.d.x f3, r31
  fmul.d f4, f1, f2
  fadd.d f5, f4, f3
  fmv.x.d r31, f5
  sd    r31, 104(sp)
  ld    r21, 104(sp)
  b     .Lf64_fma_epi
.Lf64_fma_epi:
  addi  sp, sp, 128
  jr    ra, 0
f64_sqrt:
  addi  sp, sp, -64
  sd    r16, 56(sp)
  sd    r21, 16(sp)
.Lf64_sqrt_entry:
  addi  r29, sp, 0
  sd    r29, 24(sp)
  ld    r29, 16(sp)
  ld    r30, 24(sp)
  sd    r29, 0(r30)
  ld    r29, 24(sp)
  ld    r30, 0(r29)
  sd    r30, 32(sp)
  ld    r21, 32(sp)
  bl    sqrt
  sd    r21, 40(sp)
  ld    r21, 40(sp)
  b     .Lf64_sqrt_epi
.Lf64_sqrt_epi:
  ld    r16, 56(sp)
  addi  sp, sp, 64
  jr    ra, 0
f64_abs:
  addi  sp, sp, -64
  sd    r21, 16(sp)
.Lf64_abs_entry:
  addi  r29, sp, 0
  sd    r29, 24(sp)
  ld    r29, 16(sp)
  ld    r30, 24(sp)
  sd    r29, 0(r30)
  ld    r29, 24(sp)
  ld    r30, 0(r29)
  sd    r30, 32(sp)
  ld    r29, 32(sp)
  fmv.d.x f1, r29
  fsgnjx.d f2, f1, f1
  fmv.x.d r31, f2
  sd    r31, 40(sp)
  ld    r21, 40(sp)
  b     .Lf64_abs_epi
.Lf64_abs_epi:
  addi  sp, sp, 64
  jr    ra, 0
f64_gt:
  addi  sp, sp, -96
  sd    r21, 24(sp)
  sd    r22, 32(sp)
.Lf64_gt_entry:
  addi  r29, sp, 0
  sd    r29, 40(sp)
  addi  r29, sp, 8
  sd    r29, 48(sp)
  ld    r29, 24(sp)
  ld    r30, 40(sp)
  sd    r29, 0(r30)
  ld    r29, 32(sp)
  ld    r30, 48(sp)
  sd    r29, 0(r30)
  ld    r29, 40(sp)
  ld    r30, 0(r29)
  sd    r30, 56(sp)
  ld    r29, 48(sp)
  ld    r30, 0(r29)
  sd    r30, 64(sp)
  ld    r29, 56(sp)
  fmv.d.x f1, r29
  ld    r30, 64(sp)
  fmv.d.x f2, r30
  flt.d r31, f2, f1
  sd    r31, 72(sp)
  ld    r29, 72(sp)
  addi  r28, r0, 63
  sll   r29, r29, r28
  srl   r29, r29, r28
  sd    r29, 80(sp)
  ld    r21, 80(sp)
  b     .Lf64_gt_epi
.Lf64_gt_epi:
  addi  sp, sp, 96
  jr    ra, 0
f64_lt:
  addi  sp, sp, -96
  sd    r21, 24(sp)
  sd    r22, 32(sp)
.Lf64_lt_entry:
  addi  r29, sp, 0
  sd    r29, 40(sp)
  addi  r29, sp, 8
  sd    r29, 48(sp)
  ld    r29, 24(sp)
  ld    r30, 40(sp)
  sd    r29, 0(r30)
  ld    r29, 32(sp)
  ld    r30, 48(sp)
  sd    r29, 0(r30)
  ld    r29, 40(sp)
  ld    r30, 0(r29)
  sd    r30, 56(sp)
  ld    r29, 48(sp)
  ld    r30, 0(r29)
  sd    r30, 64(sp)
  ld    r29, 56(sp)
  fmv.d.x f1, r29
  ld    r30, 64(sp)
  fmv.d.x f2, r30
  flt.d r31, f1, f2
  sd    r31, 72(sp)
  ld    r29, 72(sp)
  addi  r28, r0, 63
  sll   r29, r29, r28
  srl   r29, r29, r28
  sd    r29, 80(sp)
  ld    r21, 80(sp)
  b     .Lf64_lt_epi
.Lf64_lt_epi:
  addi  sp, sp, 96
  jr    ra, 0
f64_ord:
  addi  sp, sp, -144
  sd    r21, 32(sp)
  sd    r22, 40(sp)
.Lf64_ord_entry:
  addi  r29, sp, 0
  sd    r29, 48(sp)
  addi  r29, sp, 8
  sd    r29, 56(sp)
  ld    r29, 32(sp)
  ld    r30, 48(sp)
  sd    r29, 0(r30)
  ld    r29, 40(sp)
  ld    r30, 56(sp)
  sd    r29, 0(r30)
  ld    r29, 48(sp)
  ld    r30, 0(r29)
  sd    r30, 64(sp)
  ld    r29, 48(sp)
  ld    r30, 0(r29)
  sd    r30, 72(sp)
  ld    r29, 64(sp)
  fmv.d.x f1, r29
  ld    r30, 72(sp)
  fmv.d.x f2, r30
  feq.d r31, f1, f2
  sd    r31, 80(sp)
  ld    r29, 80(sp)
  bnez  r29, .Lf64_ord_eentry_8
  addi  r29, r0, 0
  sd    r29, 16(sp)
  ld    r29, 16(sp)
  sd    r29, 112(sp)
  b     .Lf64_ord_12
.Lf64_ord_eentry_8:
  b     .Lf64_ord_8
.Lf64_ord_8:
  ld    r29, 56(sp)
  ld    r30, 0(r29)
  sd    r30, 88(sp)
  ld    r29, 56(sp)
  ld    r30, 0(r29)
  sd    r30, 96(sp)
  ld    r29, 88(sp)
  fmv.d.x f1, r29
  ld    r30, 96(sp)
  fmv.d.x f2, r30
  feq.d r31, f1, f2
  sd    r31, 104(sp)
  ld    r29, 104(sp)
  sd    r29, 16(sp)
  ld    r29, 16(sp)
  sd    r29, 112(sp)
  b     .Lf64_ord_12
.Lf64_ord_12:
  ld    r29, 112(sp)
  addi  r28, r0, 63
  sll   r29, r29, r28
  srl   r29, r29, r28
  sd    r29, 120(sp)
  ld    r21, 120(sp)
  b     .Lf64_ord_epi
.Lf64_ord_epi:
  addi  sp, sp, 144
  jr    ra, 0
d2l:
  addi  sp, sp, -64
  sd    r21, 16(sp)
.Ld2l_entry:
  addi  r29, sp, 0
  sd    r29, 24(sp)
  ld    r29, 16(sp)
  ld    r30, 24(sp)
  sd    r29, 0(r30)
  ld    r29, 24(sp)
  ld    r30, 0(r29)
  sd    r30, 32(sp)
  ld    r29, 32(sp)
  fmv.d.x f1, r29
  fcvt.l.d r31, f1
  sd    r31, 40(sp)
  ld    r21, 40(sp)
  b     .Ld2l_epi
.Ld2l_epi:
  addi  sp, sp, 64
  jr    ra, 0
l2d:
  addi  sp, sp, -64
  sd    r21, 16(sp)
.Ll2d_entry:
  addi  r29, sp, 0
  sd    r29, 24(sp)
  ld    r29, 16(sp)
  ld    r30, 24(sp)
  sd    r29, 0(r30)
  ld    r29, 24(sp)
  ld    r30, 0(r29)
  sd    r30, 32(sp)
  ld    r29, 32(sp)
  fcvt.d.l f1, r29
  fmv.x.d r31, f1
  sd    r31, 40(sp)
  ld    r21, 40(sp)
  b     .Ll2d_epi
.Ll2d_epi:
  addi  sp, sp, 64
  jr    ra, 0
main:
  addi  sp, sp, -464
  sd    r16, 456(sp)
.Lmain_entry:
  addi  r29, sp, 0
  sd    r29, 16(sp)
  addi  r29, r0, 0
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  movz  r21, 0, lsl0
  movk  r21, 16376, lsl48
  movz  r22, 0, lsl0
  movk  r22, 16384, lsl48
  bl    f32_mul
  sd    r21, 24(sp)
  ld    r29, 24(sp)
  fmv.d.x f1, r29
  movz  r30, 0, lsl0
  movk  r30, 16392, lsl48
  fmv.d.x f2, r30
  fne.d r31, f1, f2
  sd    r31, 32(sp)
  ld    r29, 32(sp)
  bnez  r29, .Lmain_eentry_4
  b     .Lmain_8
.Lmain_eentry_4:
  b     .Lmain_4
.Lmain_4:
  la    r21, .str
  bl    puts
  sd    r21, 40(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 48(sp)
  ld    r29, 48(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 56(sp)
  ld    r29, 56(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_8
.Lmain_8:
  movz  r21, 0, lsl0
  movk  r21, 16392, lsl48
  movz  r22, 0, lsl0
  movk  r22, 16400, lsl48
  bl    f64_mul
  sd    r21, 64(sp)
  ld    r29, 64(sp)
  fmv.d.x f1, r29
  movz  r30, 0, lsl0
  movk  r30, 16424, lsl48
  fmv.d.x f2, r30
  fne.d r31, f1, f2
  sd    r31, 72(sp)
  ld    r29, 72(sp)
  bnez  r29, .Lmain_e8_11
  b     .Lmain_15
.Lmain_e8_11:
  b     .Lmain_11
.Lmain_11:
  la    r21, .str.1
  bl    puts
  sd    r21, 80(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 88(sp)
  ld    r29, 88(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 96(sp)
  ld    r29, 96(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_15
.Lmain_15:
  movz  r21, 0, lsl0
  movk  r21, 16384, lsl48
  movz  r22, 0, lsl0
  movk  r22, 16392, lsl48
  movz  r23, 0, lsl0
  movk  r23, 16368, lsl48
  bl    f64_fma
  sd    r21, 104(sp)
  ld    r29, 104(sp)
  fmv.d.x f1, r29
  movz  r30, 0, lsl0
  movk  r30, 16412, lsl48
  fmv.d.x f2, r30
  fne.d r31, f1, f2
  sd    r31, 112(sp)
  ld    r29, 112(sp)
  bnez  r29, .Lmain_e15_18
  b     .Lmain_22
.Lmain_e15_18:
  b     .Lmain_18
.Lmain_18:
  la    r21, .str.2
  bl    puts
  sd    r21, 120(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 128(sp)
  ld    r29, 128(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 136(sp)
  ld    r29, 136(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_22
.Lmain_22:
  movz  r21, 0, lsl0
  movk  r21, 16418, lsl48
  bl    f64_sqrt
  sd    r21, 144(sp)
  ld    r29, 144(sp)
  fmv.d.x f1, r29
  movz  r30, 0, lsl0
  movk  r30, 16392, lsl48
  fmv.d.x f2, r30
  fne.d r31, f1, f2
  sd    r31, 152(sp)
  ld    r29, 152(sp)
  bnez  r29, .Lmain_e22_25
  b     .Lmain_29
.Lmain_e22_25:
  b     .Lmain_25
.Lmain_25:
  la    r21, .str.3
  bl    puts
  sd    r21, 160(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 168(sp)
  ld    r29, 168(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 176(sp)
  ld    r29, 176(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_29
.Lmain_29:
  movz  r21, 0, lsl0
  movk  r21, 49174, lsl48
  bl    f64_abs
  sd    r21, 184(sp)
  ld    r29, 184(sp)
  fmv.d.x f1, r29
  movz  r30, 0, lsl0
  movk  r30, 16406, lsl48
  fmv.d.x f2, r30
  fne.d r31, f1, f2
  sd    r31, 192(sp)
  ld    r29, 192(sp)
  bnez  r29, .Lmain_e29_32
  b     .Lmain_36
.Lmain_e29_32:
  b     .Lmain_32
.Lmain_32:
  la    r21, .str.4
  bl    puts
  sd    r21, 200(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 208(sp)
  ld    r29, 208(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 216(sp)
  ld    r29, 216(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_36
.Lmain_36:
  movz  r21, 0, lsl0
  movk  r21, 16384, lsl48
  movz  r22, 0, lsl0
  movk  r22, 16368, lsl48
  bl    f64_gt
  sd    r21, 224(sp)
  ld    r29, 224(sp)
  addi  r30, r0, 1
  xor   r31, r29, r30
  snez  r31, r31
  sd    r31, 232(sp)
  ld    r29, 232(sp)
  bnez  r29, .Lmain_e36_39
  b     .Lmain_43
.Lmain_e36_39:
  b     .Lmain_39
.Lmain_39:
  la    r21, .str.5
  bl    puts
  sd    r21, 240(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 248(sp)
  ld    r29, 248(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 256(sp)
  ld    r29, 256(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_43
.Lmain_43:
  movz  r21, 0, lsl0
  movk  r21, 16384, lsl48
  movz  r22, 0, lsl0
  movk  r22, 16368, lsl48
  bl    f64_lt
  sd    r21, 264(sp)
  ld    r29, 264(sp)
  addi  r30, r0, 0
  xor   r31, r29, r30
  snez  r31, r31
  sd    r31, 272(sp)
  ld    r29, 272(sp)
  bnez  r29, .Lmain_e43_46
  b     .Lmain_50
.Lmain_e43_46:
  b     .Lmain_46
.Lmain_46:
  la    r21, .str.6
  bl    puts
  sd    r21, 280(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 288(sp)
  ld    r29, 288(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 296(sp)
  ld    r29, 296(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_50
.Lmain_50:
  movz  r21, 0, lsl0
  movk  r21, 16368, lsl48
  movz  r22, 0, lsl0
  movk  r22, 16384, lsl48
  bl    f64_ord
  sd    r21, 304(sp)
  ld    r29, 304(sp)
  addi  r30, r0, 1
  xor   r31, r29, r30
  snez  r31, r31
  sd    r31, 312(sp)
  ld    r29, 312(sp)
  bnez  r29, .Lmain_e50_53
  b     .Lmain_57
.Lmain_e50_53:
  b     .Lmain_53
.Lmain_53:
  la    r21, .str.7
  bl    puts
  sd    r21, 320(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 328(sp)
  ld    r29, 328(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 336(sp)
  ld    r29, 336(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_57
.Lmain_57:
  movz  r21, 0, lsl0
  movk  r21, 49180, lsl48
  bl    d2l
  sd    r21, 344(sp)
  ld    r29, 344(sp)
  addi  r30, r0, -7
  xor   r31, r29, r30
  snez  r31, r31
  sd    r31, 352(sp)
  ld    r29, 352(sp)
  bnez  r29, .Lmain_e57_60
  b     .Lmain_64
.Lmain_e57_60:
  b     .Lmain_60
.Lmain_60:
  la    r21, .str.8
  bl    puts
  sd    r21, 360(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 368(sp)
  ld    r29, 368(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 376(sp)
  ld    r29, 376(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_64
.Lmain_64:
  addi  r21, r0, 42
  bl    l2d
  sd    r21, 384(sp)
  ld    r29, 384(sp)
  fmv.d.x f1, r29
  movz  r30, 0, lsl0
  movk  r30, 16453, lsl48
  fmv.d.x f2, r30
  fne.d r31, f1, f2
  sd    r31, 392(sp)
  ld    r29, 392(sp)
  bnez  r29, .Lmain_e64_67
  b     .Lmain_71
.Lmain_e64_67:
  b     .Lmain_67
.Lmain_67:
  la    r21, .str.9
  bl    puts
  sd    r21, 400(sp)
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 408(sp)
  ld    r29, 408(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 416(sp)
  ld    r29, 416(sp)
  ld    r30, 16(sp)
  sw    r29, 0(r30)
  b     .Lmain_71
.Lmain_71:
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 424(sp)
  ld    r29, 424(sp)
  addi  r30, r0, 0
  xor   r31, r29, r30
  snez  r31, r31
  sd    r31, 432(sp)
  ld    r29, 432(sp)
  bnez  r29, .Lmain_e71_76
  b     .Lmain_74
.Lmain_e71_76:
  b     .Lmain_76
.Lmain_74:
  la    r21, .str.10
  bl    puts
  sd    r21, 440(sp)
  b     .Lmain_76
.Lmain_76:
  ld    r29, 16(sp)
  lw    r30, 0(r29)
  sd    r30, 448(sp)
  ld    r21, 448(sp)
  b     .Lmain_epi
.Lmain_epi:
  ld    r16, 456(sp)
  addi  sp, sp, 464
  jr    ra, 0
