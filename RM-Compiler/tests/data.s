.data
g:
  .quad 42
msg:
  .byte 104, 101, 108, 108, 111, 0
.text
use_struct:
  addi  sp, sp, -96
  sd    r21, -8(sp)
.Luse_struct_entry:
  ld    r29, -8(sp)
  ld    r30, 0(r29)
  sd    r30, -16(sp)
  ld    r29, -8(sp)
  addi  r30, r0, 8
  add   r29, r29, r30
  sd    r29, -24(sp)
  ld    r29, -24(sp)
  lw    r30, 0(r29)
  sd    r30, -32(sp)
  ld    r29, -32(sp)
  sd    r29, -40(sp)
  ld    r29, -16(sp)
  ld    r30, -40(sp)
  add   r31, r29, r30
  sd    r31, -48(sp)
  ld    r29, -8(sp)
  addi  r30, r0, 12
  add   r29, r29, r30
  sd    r29, -56(sp)
  ld    r29, -56(sp)
  lw    r30, 0(r29)
  sd    r30, -64(sp)
  ld    r29, -64(sp)
  sd    r29, -72(sp)
  ld    r29, -48(sp)
  ld    r30, -72(sp)
  add   r31, r29, r30
  sd    r31, -80(sp)
  ld    r21, -80(sp)
  b     .Luse_struct_epi
.Luse_struct_epi:
  addi  sp, sp, 96
  jr    ra, 0
pick:
  addi  sp, sp, -64
  sd    r21, -8(sp)
.Lpick_entry:
  ld    r29, -8(sp)
  addi  r30, r0, 3
  sltu  r31, r29, r30
  sd    r31, -16(sp)
  ld    r29, -8(sp)
  addi  r30, r0, 10
  mul   r31, r29, r30
  sd    r31, -24(sp)
  ld    r29, -24(sp)
  addi  r30, r0, 10
  add   r31, r29, r30
  sd    r31, -32(sp)
  ld    r1, -16(sp)
  ld    r29, -32(sp)
  addi  r30, r0, 99
  csel  r31, r29, r30, c1
  sd    r31, -40(sp)
  ld    r21, -40(sp)
  b     .Lpick_epi
.Lpick_epi:
  addi  sp, sp, 64
  jr    ra, 0
gl:
  addi  sp, sp, -32
.Lgl_entry:
  la    r29, g
  ld    r30, 0(r29)
  sd    r30, -8(sp)
  ld    r21, -8(sp)
  b     .Lgl_epi
.Lgl_epi:
  addi  sp, sp, 32
  jr    ra, 0
mlen:
  addi  sp, sp, -32
  sd    ra, 24(sp)
.Lmlen_entry:
  la    r21, msg
  bl    strlen
  sd    r21, -8(sp)
  ld    r21, -8(sp)
  b     .Lmlen_epi
.Lmlen_epi:
  ld    ra, 24(sp)
  addi  sp, sp, 32
  jr    ra, 0
getc2:
  addi  sp, sp, -48
  sd    r21, -8(sp)
.Lgetc2_entry:
  la    r29, msg
  ld    r30, -8(sp)
  add   r29, r29, r30
  sd    r29, -16(sp)
  ld    r29, -16(sp)
  lbu   r30, 0(r29)
  sd    r30, -24(sp)
  ld    r21, -24(sp)
  b     .Lgetc2_epi
.Lgetc2_epi:
  addi  sp, sp, 48
  jr    ra, 0
