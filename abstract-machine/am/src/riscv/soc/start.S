.section entry, "ax"
.globl _start
.type _start, @function

_start:
  mv s0, zero
  la sp, _stack_pointer

  // FSBL: 将 SSBL 从 Flash 复制到 SRAM
  la t0, _ssbl_lma
  la t1, _ssbl_start
  la t2, _ssbl_end
1:
  beq t1, t2, 2f
  lw a3, 0(t0)
  sw a3, 0(t1)
  addi t0, t0, 4
  addi t1, t1, 4
  j 1b

  // 跳转到 SSBL 的 SRAM 运行地址
2:
  call _trm_init

.size _start, . - _start
