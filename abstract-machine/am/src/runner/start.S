#include "platform_config.h"

.section entry, "ax"
.globl _start
.type _start, @function

_start:
  mv s0, zero
  .option push
  .option norelax
  la gp, __global_pointer$
  .option pop
  la sp, _stack_pointer
#if CONFIG_BOOT_FROM_FLASH
  call __am_bootloader_stage1
#else
  la t0, _bss_start
  la t1, _bss_end
1:
  bgeu t0, t1, 2f
  sb zero, 0(t0)
  addi t0, t0, 1
  j 1b
2:
#endif
  call _trm_init

.size _start, . - _start
