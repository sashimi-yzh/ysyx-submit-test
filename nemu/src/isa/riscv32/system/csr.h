#ifndef NEMU_RISCV32_CSR_H
#define NEMU_RISCV32_CSR_H

#include "isa.h"

// 未实现的 CSR 或不允许的写操作返回 false。
bool csr_read(const CPU_state *cpu, uint32_t csr, word_t *value);
bool csr_write(CPU_state *cpu, uint32_t csr, word_t value);

// 更新机器态异常状态并返回跳转目标。
vaddr_t isa_raise_trap(CPU_state *cpu, word_t cause, vaddr_t epc);
vaddr_t isa_mret(CPU_state *cpu);

#endif
