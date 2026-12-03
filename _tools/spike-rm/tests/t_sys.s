# t_sys.s - 原子/CSR/成对访存/CSEL 综合流（rmsim 与 spike-rm 对比）
.text
_start:
  la    r10, _buf
  li    r11, 100
  sd    r11, 0(r10)          # _buf = 100
  li    r12, 7
  amoadd.d r13, r12, (r10)   # r13 = 100, _buf = 107
  li    r14, 0x100
  amoswap.d r15, r14, (r10)  # r15 = 107, _buf = 256
  amoor.d  r16, r12, (r10)   # 256|7 = 263
  amoand.d r17, r12, (r10)   # 263&7 = 7
  amoxor.d r18, r12, (r10)   # 7^7 = 0
  amomin.d r19, r12, (r10)   # min(0,7)=0 -> 写 0
  amomax.d r20, r12, (r10)   # max(0,7)=7 -> 写 7
  amominu.d r21, r12, (r10)  # minu(7,7)=7
  amomaxu.d r22, r12, (r10)  # 7
  # CAS 命中：内存 7，期望 7 -> 写 42
  li    r23, 42
  li    r24, 7
  cas.d r24, r23, (r10)      # r24 = 7（旧值），_buf = 42
  # 成对访存
  li    r8, 0x1234
  li    r9, 0x5678
  stp   r8, 16(r10)          # 16(r10)=r8, 24(r10)=r9
  ldp   r25, 16(r10)
  # CSR：csrrw/csrrs/csrrwi
  li    r26, 0x305
  csrrw r0, 0x305, r24       # mtvec <- 7, r0(rd=0) 不链接
  csrrs r27, 0x305, r0       # r27 = 7
  csrrwi r28, 0x300, 3       # mstatus <- 3, r28 = 旧值
  # CSEL/CMOV/CSELI：条件寄存器 c1 = r1 的 bit0
  li    r1, 1
  li    r29, 111
  li    r30, 222
  csel  r31, r29, r30, c1    # 条件真 -> 111
  li    r1, 0
  cmov  r5, r29, c1          # 条件假 -> 不写（r5 保持 0）
  cseli r6, r29, 33, c1      # 条件假 -> 33
  # 索引访存
  la    r10, _buf
  ldx   r7, r10, r11         # 地址 0x10000+100
  sbx   r23, r10, r12        # 写 _buf+7
  # 结果汇总到退出码
  li    r21, 0
  add   r21, r21, r13        # 100
  add   r21, r21, r27        # +7 = 107
  add   r21, r21, r31        # +111 = 218
  ecall                      # 退出码 = 218 & 0xff = 218
.data
_buf:  .zero 48
