.text
.option norelax
.globl main
.type main, @function
main:
  la t0, .Lpatch
  li t1, 0x00200593   # addi a1, zero, 2
  li t2, 1            # 首次执行应读到原指令。
  li a2, 2
  li a0, 1
  j .Lpatch

.Lpass:
  li a0, 0
.Ldone:
  ebreak

  # 将改写指令、fence.i 和重取目标放在同一条缓存行内。
.balign 32
.Lrewrite:
  sw t1, 0(t0)
  fence.i
.Lpatch:
  addi a1, zero, 1
  bne a1, t2, .Ldone
  addi t2, t2, 1
  beq t2, a2, .Lrewrite
  j .Lpass
.size main, . - main
