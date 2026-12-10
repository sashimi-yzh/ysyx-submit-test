#ifndef AM_RISCV_H
#define AM_RISCV_H

#define AM_ISA_ID_riscv32e 1
#define AM_ISA_ID_riscv32 2

#if ISA == AM_ISA_ID_riscv32e
#define CONFIG_GPR_COUNT 16
#define CONFIG_SYSCALL_GPR 15
#elif ISA == AM_ISA_ID_riscv32
#define CONFIG_GPR_COUNT 32
#define CONFIG_SYSCALL_GPR 17
#endif

#ifndef __ASSEMBLER__
#include <stdint.h>

struct Context {
  // trap.S 按物理寄存器编号预留保存区，随后保存 trap 相关 CSR 快照。
  // x0 无需保存，x2(sp) 由异常帧基址恢复；pdir 与寄存器区重叠以保持 AM ABI。
  union {
    void *pdir;
    uintptr_t gpr[CONFIG_GPR_COUNT];
  };
  uintptr_t mcause;
  uintptr_t mstatus;
  uintptr_t mepc;
  uintptr_t mtval;
} __attribute__((aligned(16)));

#define GPR1 gpr[CONFIG_SYSCALL_GPR]
#define GPR2 gpr[0]
#define GPR3 gpr[0]
#define GPR4 gpr[0]
#define GPRx gpr[0]

#endif
#endif
