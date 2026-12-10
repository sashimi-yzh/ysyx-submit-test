.text
.globl main
.type main, @function
main:
  li a0, 1
  la t0, .Lword
  li t1, 0
  li a1, 1

  # 跳转后，顺序路径上的存储和寄存器写入都应被取消。
  bne a1, zero, .Ltaken
  sw a1, 0(t0)
  addi t1, zero, 1
.Ltaken:
  bnez t1, .Ldone
  lw t2, 0(t0)
  bnez t2, .Ldone

  li a0, 2
  beq a1, zero, .Ldone
  addi t1, t1, 1
  bne t1, a1, .Ldone

  li a0, 3
  jal .Ldirect
.Ljal_link:
  j .Ldone
.Ldirect:
  la a2, .Ljal_link
  bne ra, a2, .Ldone

  # JALR 清除目标地址最低位，再把 PC+4 写回链接寄存器。
  li a0, 4
  la ra, .Lindirect + 1
  jalr ra, 0(ra)
.Ljalr_link:
  j .Ldone
.Lindirect:
  la a2, .Ljalr_link
  bne ra, a2, .Ldone
  li a0, 0
.Ldone:
  ebreak
.size main, . - main

.bss
.balign 4
.Lword:
  .zero 4
