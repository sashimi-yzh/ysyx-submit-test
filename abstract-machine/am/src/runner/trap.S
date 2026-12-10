#include "arch/riscv.h"

#define REG_BYTES 4

#define REGS_LO16(f) \
      f( 1)       f( 3) f( 4) f( 5) f( 6) f( 7) f( 8) f( 9) \
f(10) f(11) f(12) f(13) f(14) f(15)
#if CONFIG_GPR_COUNT == 32
#define REGS_HI16(f) \
                                    f(16) f(17) f(18) f(19) \
f(20) f(21) f(22) f(23) f(24) f(25) f(26) f(27) f(28) f(29) \
f(30) f(31)
#else
#define REGS_HI16(f)
#endif

#define REGS(f) REGS_LO16(f) REGS_HI16(f)

/* x0 不需要保存；x2(sp) 通过释放整个异常帧恢复，因此不参与逐寄存器 PUSH/POP。 */
#define PUSH(n) sw x ## n, (n * REG_BYTES)(sp);
#define POP(n)  lw x ## n, (n * REG_BYTES)(sp);

/* 向上取整到 16 字节，保证调用 C 处理函数时栈仍符合 ABI。 */
#define CONTEXT_SIZE  (((CONFIG_GPR_COUNT + 4) * REG_BYTES + 15) & -16)
#define OFFSET_CAUSE  ((CONFIG_GPR_COUNT + 0) * REG_BYTES)
#define OFFSET_STATUS ((CONFIG_GPR_COUNT + 1) * REG_BYTES)
#define OFFSET_EPC    ((CONFIG_GPR_COUNT + 2) * REG_BYTES)
#define OFFSET_TVAL   ((CONFIG_GPR_COUNT + 3) * REG_BYTES)

.align 3
.globl __am_asm_trap
__am_asm_trap:
  /* 先建立完整异常帧，再读取会被 C 函数改写的临时寄存器。 */
  addi sp, sp, -CONTEXT_SIZE

  REGS(PUSH)

  csrr t0, mcause
  sw t0, OFFSET_CAUSE(sp)
  csrr t0, mstatus
  sw t0, OFFSET_STATUS(sp)
  csrr t0, mepc
  sw t0, OFFSET_EPC(sp)
  csrr t0, mtval
  sw t0, OFFSET_TVAL(sp)

  /* C 层可以返回另一个 Context，从而完成内核上下文切换。 */
  mv a0, sp
  call __am_irq_handle
  mv sp, a0

  lw t1, OFFSET_STATUS(sp)
  lw t2, OFFSET_EPC(sp)
  csrw mstatus, t1
  csrw mepc, t2

  REGS(POP)

  /* x2 在此恢复为进入异常前的值。 */
  addi sp, sp, CONTEXT_SIZE
  mret
