.data
.text
sel:
  addi  sp, sp, -64
  sd    r21, 8(sp)
  sd    r22, 16(sp)
  sd    r23, 24(sp)
.Lsel_entry:
  ld    r29, 8(sp)
  addi  r30, r0, 0
  xor   r31, r29, r30
  seqz  r31, r31
  sd    r31, 32(sp)
  ld    r1, 32(sp)
  ld    r29, 24(sp)
  ld    r30, 16(sp)
  csel  r31, r29, r30, c1
  sd    r31, 40(sp)
  ld    r21, 40(sp)
  b     .Lsel_epi
.Lsel_epi:
  addi  sp, sp, 64
  jr    ra, 0
maxv:
  addi  sp, sp, -48
  sd    r21, 8(sp)
  sd    r22, 16(sp)
.Lmaxv_entry:
  ld    r29, 8(sp)
  ld    r30, 16(sp)
  slt   r1, r29, r30
  csel  r31, r30, r29, c1
  sd    r31, 24(sp)
  ld    r21, 24(sp)
  b     .Lmaxv_epi
.Lmaxv_epi:
  addi  sp, sp, 48
  jr    ra, 0
cmpb:
  addi  sp, sp, -64
  sd    r21, 8(sp)
  sd    r22, 16(sp)
.Lcmpb_entry:
  ld    r29, 8(sp)
  ld    r30, 16(sp)
  slt   r31, r29, r30
  sd    r31, 24(sp)
  ld    r29, 8(sp)
  addi  r30, r0, 1
  sll   r31, r29, r30
  sd    r31, 32(sp)
  ld    r29, 16(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  sd    r31, 40(sp)
  ld    r1, 24(sp)
  ld    r29, 32(sp)
  ld    r30, 40(sp)
  csel  r31, r29, r30, c1
  sd    r31, 48(sp)
  ld    r21, 48(sp)
  b     .Lcmpb_epi
.Lcmpb_epi:
  addi  sp, sp, 64
  jr    ra, 0
