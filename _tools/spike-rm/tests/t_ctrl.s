# t_ctrl.s - 控制流：全部条件分支 / 零比较 / 位测试 / JAL / JALR / rd=0 不链接
.text
_start:
  li    r21, 0
  li    r20, 5
  li    r22, 5
  beq   r20, r22, L1
  addi  r21, r21, 100
L1:
  bne   r20, r22, L1x
  addi  r21, r21, 1          # 1
L1x:
  li    r23, 3
  blt   r23, r20, L2
  addi  r21, r21, 100
L2:
  bge   r20, r23, L3
  addi  r21, r21, 100
L3:
  li    r24, -1
  bltu  r23, r24, L4
  addi  r21, r21, 100
L4:
  bgeu  r24, r23, L5
  addi  r21, r21, 100
L5:
  beqz  r0, L6
  addi  r21, r21, 100
L6:
  bnez  r20, L7
  addi  r21, r21, 100
L7:
  li    r25, -2
  bltz  r25, L8
  addi  r21, r21, 100
L8:
  bgez  r20, L9
  addi  r21, r21, 100
L9:
  blez  r25, L10
  addi  r21, r21, 100
L10:
  li    r26, 0
  blez  r26, L11
  addi  r21, r21, 100
L11:
  bgtz  r20, L12
  addi  r21, r21, 100
L12:
  bgtz  r26, L13
  addi  r21, r21, 1          # 2
L13:
  li    r27, 0x10
  tbz   r27, 4, L14
  addi  r21, r21, 100
L14:
  tbnz  r27, 4, L15
  addi  r21, r21, 100
L15:
  jal   r28, J1              # 链接到 r28
  addi  r21, r21, 100
J1:
  jal   r0, J2               # rd=0：不链接（r0 不变）
  addi  r21, r21, 1          # 3
J2:
  la    r29, J3
  jalr  r30, r29, 0          # 链接到 r30
  addi  r21, r21, 100
J3:
  la    r31, J4
  jalr  r0, r31, 0           # rd=0：不链接
  addi  r21, r21, 100
J4:
  add   r21, r21, r0         # r0 应为 0（rd=0 不链接）
  addi  r21, r21, 1          # 4
  ecall                      # 退出码 = r21 & 0xff
