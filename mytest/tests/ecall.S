.equ MIE,  0x08
.equ MPIE, 0x80

.text
.globl main
.type main, @function
main:
  la t0, .Lhandler
  csrw mtvec, t0
  li a1, 0
  li a0, 1
  csrsi mstatus, MIE
.Lecall:
  ecall
  # 处理器应进入一次，返回后从这里恢复。
  addi a1, a1, -1
  bnez a1, .Ldone

  # mret 从 MPIE 恢复 MIE，并将 MPIE 置一。
  li a0, 4
  csrr t0, mstatus
  andi t0, t0, MIE | MPIE
  li t1, MIE | MPIE
  bne t0, t1, .Ldone
  li a0, 0
  j .Ldone

.balign 4
.Lhandler:
  li a0, 2
  csrr t0, mcause
  li t1, 11
  bne t0, t1, .Ldone
  csrr t0, mepc
  la t1, .Lecall
  bne t0, t1, .Ldone
  csrr t1, mtval
  bnez t1, .Ldone

  # 陷入时原 MIE 转入 MPIE，MIE 清零。
  li a0, 3
  csrr t1, mstatus
  andi t1, t1, MIE | MPIE
  li t2, MPIE
  bne t1, t2, .Ldone
  addi a1, a1, 1
  addi t0, t0, 4
  csrw mepc, t0
  li a0, 1
  mret
.Ldone:
  ebreak
.size main, . - main
