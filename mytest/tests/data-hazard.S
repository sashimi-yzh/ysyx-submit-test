.text
.globl main
.type main, @function
main:
  # 两个源寄存器分别依赖前两条指令。
  li a0, 1
  li t0, 7
  li t1, 3
  sub t2, t0, t1
  li a2, 4
  bne t2, a2, .Ldone

  # 最近的写入来自 load，即使更旧的 ALU 结果已经可用也要等待。
  li a0, 2
  la a1, .Lwords
  li t0, -1
  lw t0, 0(a1)
  addi t1, t0, 1
  li a2, 42
  bne t1, a2, .Ldone

  # 紧邻的 store 和分支都需要 load 的结果。
  li a0, 3
  li a2, 41
  li t0, 0
  lw t0, 0(a1)
  sw t0, 4(a1)
  li t1, 0
  lw t1, 4(a1)
  bne t1, a2, .Ldone

  # 写 x0 的结果不能参与旁路。
  li a0, 4
  li a2, 1
  addi zero, zero, 9
  addi t0, zero, 1
  bne t0, a2, .Ldone
  li a0, 0
.Ldone:
  ebreak
.size main, . - main

.data
.balign 4
.Lwords:
  .word 41, 0
