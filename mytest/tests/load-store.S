.text
.globl main
.type main, @function
main:
  la a1, .Lwords
  li a0, 1
  li t0, 0x88776655
  sw t0, 0(a1)
  li t1, 0x01234567
  sw t1, 4(a1)
  lw t2, 0(a1)
  bne t2, t0, .Ldone

  # 写入字节 1，检查截断、符号扩展和相邻字节。
  li a0, 2
  li t0, 0x1a5
  sb t0, 1(a1)
  lb t0, 1(a1)
  li t2, -91            # 有符号的 0xa5。
  bne t0, t2, .Ldone
  lbu t0, 1(a1)
  li t2, 0xa5
  bne t0, t2, .Ldone
  lw t0, 0(a1)
  li t2, 0x8877a555
  bne t0, t2, .Ldone

  # 写入高半字，检查低半字和下一个字保持原值。
  li a0, 3
  li t0, 0x123480f1
  sh t0, 2(a1)
  lh t0, 2(a1)
  li t2, -32527         # 有符号的 0x80f1。
  bne t0, t2, .Ldone
  lhu t0, 2(a1)
  li t2, 0x80f1
  bne t0, t2, .Ldone
  lw t0, 0(a1)
  li t2, 0x80f1a555
  bne t0, t2, .Ldone
  lw t0, 4(a1)
  bne t0, t1, .Ldone
  li a0, 0
.Ldone:
  ebreak
.size main, . - main

.bss
.balign 4
.Lwords:
  .zero 8
