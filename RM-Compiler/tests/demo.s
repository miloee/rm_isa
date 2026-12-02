.data
.text
fib:
  addi  sp, sp, -128
  sd    r16, 120(sp)
  sd    r21, 24(sp)
.Lfib_entry:
  ld    r29, 24(sp)
  addi  r30, r0, 2
  slt   r31, r29, r30
  sd    r31, 32(sp)
  ld    r29, 32(sp)
  bnez  r29, .Lfib_eentry_11
  ld    r29, 24(sp)
  sd    r29, 0(sp)
  addi  r29, r0, 0
  sd    r29, 8(sp)
  ld    r29, 0(sp)
  sd    r29, 40(sp)
  ld    r29, 8(sp)
  sd    r29, 56(sp)
  b     .Lfib_3
.Lfib_eentry_11:
  addi  r29, r0, 0
  sd    r29, 0(sp)
  ld    r29, 24(sp)
  sd    r29, 8(sp)
  ld    r29, 0(sp)
  sd    r29, 96(sp)
  ld    r29, 8(sp)
  sd    r29, 104(sp)
  b     .Lfib_11
.Lfib_3:
  ld    r29, 40(sp)
  addi  r30, r0, -1
  add   r31, r29, r30
  sd    r31, 72(sp)
  ld    r21, 72(sp)
  bl    fib
  sd    r21, 80(sp)
  ld    r29, 40(sp)
  addi  r30, r0, -2
  add   r31, r29, r30
  sd    r31, 48(sp)
  ld    r29, 80(sp)
  ld    r30, 56(sp)
  add   r31, r29, r30
  sd    r31, 64(sp)
  ld    r29, 40(sp)
  addi  r30, r0, 4
  sltu  r31, r29, r30
  sd    r31, 88(sp)
  ld    r29, 88(sp)
  bnez  r29, .Lfib_e3_11
  ld    r29, 48(sp)
  sd    r29, 0(sp)
  ld    r29, 64(sp)
  sd    r29, 8(sp)
  ld    r29, 0(sp)
  sd    r29, 40(sp)
  ld    r29, 8(sp)
  sd    r29, 56(sp)
  b     .Lfib_3
.Lfib_e3_11:
  ld    r29, 64(sp)
  sd    r29, 0(sp)
  ld    r29, 48(sp)
  sd    r29, 8(sp)
  ld    r29, 0(sp)
  sd    r29, 96(sp)
  ld    r29, 8(sp)
  sd    r29, 104(sp)
  b     .Lfib_11
.Lfib_11:
  ld    r29, 104(sp)
  ld    r30, 96(sp)
  add   r31, r29, r30
  sd    r31, 112(sp)
  ld    r21, 112(sp)
  b     .Lfib_epi
.Lfib_epi:
  ld    r16, 120(sp)
  addi  sp, sp, 128
  jr    ra, 0
abs2:
  addi  sp, sp, -32
  sd    r21, 8(sp)
.Labs2_entry:
  ld    r29, 8(sp)
  slt   r1, r29, r0
  neg   r30, r29
  csel  r31, r30, r29, c1
  sd    r31, 16(sp)
  ld    r21, 16(sp)
  b     .Labs2_epi
.Labs2_epi:
  addi  sp, sp, 32
  jr    ra, 0
sum:
  addi  sp, sp, -128
  sd    r21, 24(sp)
  sd    r22, 32(sp)
.Lsum_entry:
  ld    r29, 32(sp)
  addi  r30, r0, 0
  slt   r31, r30, r29
  sd    r31, 40(sp)
  ld    r29, 40(sp)
  bnez  r29, .Lsum_eentry_6
  addi  r29, r0, 0
  sd    r29, 0(sp)
  ld    r29, 0(sp)
  sd    r29, 48(sp)
  b     .Lsum_4
.Lsum_eentry_6:
  addi  r29, r0, 0
  sd    r29, 0(sp)
  addi  r29, r0, 0
  sd    r29, 8(sp)
  ld    r29, 0(sp)
  sd    r29, 64(sp)
  ld    r29, 8(sp)
  sd    r29, 80(sp)
  b     .Lsum_6
.Lsum_4:
  ld    r21, 48(sp)
  b     .Lsum_epi
.Lsum_6:
  ld    r29, 24(sp)
  ld    r30, 64(sp)
  addi  r31, r0, 8
  mul   r30, r30, r31
  add   r29, r29, r30
  sd    r29, 88(sp)
  ld    r29, 88(sp)
  ld    r30, 0(r29)
  sd    r30, 96(sp)
  ld    r29, 96(sp)
  ld    r30, 80(sp)
  add   r31, r29, r30
  sd    r31, 56(sp)
  ld    r29, 64(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  sd    r31, 72(sp)
  ld    r29, 72(sp)
  ld    r30, 32(sp)
  xor   r31, r29, r30
  seqz  r31, r31
  sd    r31, 104(sp)
  ld    r29, 104(sp)
  bnez  r29, .Lsum_e6_4
  ld    r29, 72(sp)
  sd    r29, 0(sp)
  ld    r29, 56(sp)
  sd    r29, 8(sp)
  ld    r29, 0(sp)
  sd    r29, 64(sp)
  ld    r29, 8(sp)
  sd    r29, 80(sp)
  b     .Lsum_6
.Lsum_e6_4:
  ld    r29, 56(sp)
  sd    r29, 0(sp)
  ld    r29, 0(sp)
  sd    r29, 48(sp)
  b     .Lsum_4
.Lsum_epi:
  addi  sp, sp, 128
  jr    ra, 0
vsum:
  addi  sp, sp, -128
  sd    r21, 24(sp)
  sd    r22, 32(sp)
.Lvsum_entry:
  ld    r29, 32(sp)
  addi  r30, r0, 0
  addi  r28, r0, 32
  sll   r29, r29, r28
  sra   r29, r29, r28
  addi  r28, r0, 32
  sll   r30, r30, r28
  sra   r30, r30, r28
  slt   r31, r30, r29
  sd    r31, 40(sp)
  ld    r29, 40(sp)
  bnez  r29, .Lvsum_eentry_4
  addi  r29, r0, 0
  sd    r29, 0(sp)
  ld    r29, 0(sp)
  sd    r29, 56(sp)
  b     .Lvsum_6
.Lvsum_eentry_4:
  b     .Lvsum_4
.Lvsum_4:
  ld    r29, 32(sp)
  addi  r28, r0, 32
  sll   r29, r29, r28
  srl   r29, r29, r28
  sd    r29, 48(sp)
  addi  r29, r0, 0
  sd    r29, 0(sp)
  addi  r29, r0, 0
  sd    r29, 8(sp)
  ld    r29, 0(sp)
  sd    r29, 72(sp)
  ld    r29, 8(sp)
  sd    r29, 88(sp)
  b     .Lvsum_8
.Lvsum_6:
  ld    r21, 56(sp)
  b     .Lvsum_epi
.Lvsum_8:
  ld    r29, 24(sp)
  ld    r30, 72(sp)
  addi  r31, r0, 4
  mul   r30, r30, r31
  add   r29, r29, r30
  sd    r29, 96(sp)
  ld    r29, 96(sp)
  lw    r30, 0(r29)
  sd    r30, 104(sp)
  ld    r29, 104(sp)
  ld    r30, 88(sp)
  add   r31, r29, r30
  addi  r28, r0, 32
  sll   r31, r31, r28
  sra   r31, r31, r28
  sd    r31, 64(sp)
  ld    r29, 72(sp)
  addi  r30, r0, 1
  add   r31, r29, r30
  sd    r31, 80(sp)
  ld    r29, 80(sp)
  ld    r30, 48(sp)
  xor   r31, r29, r30
  seqz  r31, r31
  sd    r31, 112(sp)
  ld    r29, 112(sp)
  bnez  r29, .Lvsum_e8_6
  ld    r29, 80(sp)
  sd    r29, 0(sp)
  ld    r29, 64(sp)
  sd    r29, 8(sp)
  ld    r29, 0(sp)
  sd    r29, 72(sp)
  ld    r29, 8(sp)
  sd    r29, 88(sp)
  b     .Lvsum_8
.Lvsum_e8_6:
  ld    r29, 64(sp)
  sd    r29, 0(sp)
  ld    r29, 0(sp)
  sd    r29, 56(sp)
  b     .Lvsum_6
.Lvsum_epi:
  addi  sp, sp, 128
  jr    ra, 0
