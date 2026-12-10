#ifndef NEMU_ISA_H
#define NEMU_ISA_H

#include "common.h"

// 构建时选择 RV32E 或 RV32，两者共用执行实现。
#define NEMU_ISA_ID_riscv32e 1
#define NEMU_ISA_ID_riscv32 2

#if ISA == NEMU_ISA_ID_riscv32e
#define CONFIG_GPR_COUNT 16
#elif ISA == NEMU_ISA_ID_riscv32
#define CONFIG_GPR_COUNT 32
#else
#error "ISA must be riscv32e or riscv32"
#endif

// 单个 CPU 实例的通用寄存器、PC 和机器态 CSR。
typedef struct {
  word_t gpr[CONFIG_GPR_COUNT];
  vaddr_t pc;
  word_t mstatus;
  vaddr_t mtvec;
  vaddr_t mepc;
  word_t mcause;
  word_t mtval;
} CPU_state;

struct Decode;
struct AddressSpace;

// 从指定地址开始执行，初始化寄存器和机器态状态。
void isa_reset(CPU_state *cpu, vaddr_t reset_vector);

// 执行一条指令，填写下一 PC 和退休记录，由模型层提交 PC。
void isa_exec_once(CPU_state *cpu, struct AddressSpace *space,
                   struct Decode *s);

#endif
