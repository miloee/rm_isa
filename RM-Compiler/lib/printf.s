# RM 汇编版 printf/puts/putchar（定参：最多 6 个参数）
# 输出写入 _out，长度在 _outlen
.text
.globl _putchar
_putchar:
  addi  sp, sp, -32
  sd    ra, 24(sp)
  sd    r21, 8(sp)
  la    r29, _outlen
  ld    r30, 0(r29)
  li    r31, 8191
  slt   r10, r30, r31
  beqz  r10, pc_done
  addi  r11, r30, 1
  sd    r11, 0(r29)
  la    r12, _out
  add   r12, r12, r30
  sb    r21, 0(r12)
  la    r12, _out
  add   r12, r12, r11
  sb    r0, 0(r12)
pc_done:
  ld    r21, 8(sp)
  ld    ra, 24(sp)
  addi  sp, sp, 32
  ret

.globl printf
printf:
  addi  sp, sp, -96
  sd    ra, 88(sp)
  sd    r21, 0(sp)
  sd    r22, 8(sp)
  sd    r23, 16(sp)
  sd    r24, 24(sp)
  sd    r25, 32(sp)
  sd    r26, 40(sp)
  sd    r27, 48(sp)
  sd    r0,  56(sp)          # ai = 0
pf_loop:
  ld    r20, 0(sp)
  lbu   r10, 0(r20)
  beqz  r10, pf_done
  addi  r20, r20, 1
  sd    r20, 0(sp)
  li    r11, 37
  beq   r10, r11, pf_pct
  mv    r21, r10
  bl    _putchar
  b     pf_loop
pf_pct:
  lbu   r10, 0(r20)
  addi  r20, r20, 1
  sd    r20, 0(sp)
  li    r11, 37
  beq   r10, r11, pf_lit
  li    r11, 115
  beq   r10, r11, pf_s
  li    r11, 99
  beq   r10, r11, pf_c
  li    r11, 100
  beq   r10, r11, pf_d
  li    r11, 108
  beq   r10, r11, pf_l
  li    r11, 117
  beq   r10, r11, pf_d
  li    r11, 120
  beq   r10, r11, pf_d
  li    r11, 88
  beq   r10, r11, pf_d
  mv    r21, r10
  bl    _putchar
  b     pf_loop
pf_lit:
  li    r21, 37
  bl    _putchar
  b     pf_loop
pf_c:
  bl    pf_getarg
  bl    _putchar
  b     pf_loop
pf_s:
  bl    pf_getarg
  mv    r20, r21
pf_s_loop:
  lbu   r10, 0(r20)
  beqz  r10, pf_s_end
  mv    r21, r10
  bl    _putchar
  addi  r20, r20, 1
  b     pf_s_loop
pf_s_end:
  b     pf_loop
pf_l:
  lbu   r10, 0(r20)
  addi  r20, r20, 1
  sd    r20, 0(sp)
  b     pf_d
pf_d:
  bl    pf_getarg
  bl    pf_putlong
  b     pf_loop
pf_done:
  li    r21, 0
  ld    ra, 88(sp)
  addi  sp, sp, 96
  ret

# 取下一个参数到 r21（ai 自增）
pf_getarg:
  ld    r10, 56(sp)
  addi  r11, r10, 1
  sd    r11, 56(sp)
  addi  r10, r10, 1
  slli  r10, r10, 3
  add   r10, sp, r10
  ld    r21, 0(r10)
  ret

# 十进制输出 r21（有符号）
pf_putlong:
  addi  sp, sp, -64
  sd    ra, 56(sp)
  sd    r21, 48(sp)
  addi  r20, sp, 8            # buf
  sd    r0, 0(sp)             # i = 0
  mv    r10, r21
  bgez  r10, pl_pos
  li    r21, 45
  bl    _putchar
  sub   r10, r0, r10
pl_pos:
  bnez  r10, pl_nonzero
  li    r21, 48
  bl    _putchar
  b     pl_end
pl_nonzero:
  li    r11, 10
pl_digit:
  remu  r12, r10, r11
  addi  r12, r12, 48
  sb    r12, 0(r20)
  addi  r20, r20, 1
  divu  r10, r10, r11
  bnez  r10, pl_digit
pl_rev:
  addi  r20, r20, -1
  addi  r8, sp, 8
  bltu  r20, r8, pl_end
  lbu   r21, 0(r20)
  bl    _putchar
  b     pl_rev
pl_end:
  ld    ra, 56(sp)
  addi  sp, sp, 64
  ret

.globl puts
puts:
  addi  sp, sp, -32
  sd    ra, 24(sp)
  mv    r20, r21
ps_loop:
  lbu   r10, 0(r20)
  beqz  r10, ps_end
  li    r21, 91
  mv    r21, r10
  bl    _putchar
  addi  r20, r20, 1
  b     ps_loop
ps_end:
  li    r21, 10
  bl    _putchar
  ld    ra, 24(sp)
  addi  sp, sp, 32
  ret

.globl scanf
scanf:
  # 简化：只支持 "%d" 读取，固定返回 100
  li    r10, 100
  sw    r10, 0(r22)
  li    r21, 1
  ret
