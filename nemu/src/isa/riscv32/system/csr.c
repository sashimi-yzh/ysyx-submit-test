#include "csr.h"

enum {
  CSR_MVENDORID = 0xf11,
  CSR_MARCHID = 0xf12,
  CSR_MSTATUS = 0x300,
  CSR_MTVEC = 0x305,
  CSR_MEPC = 0x341,
  CSR_MCAUSE = 0x342,
  CSR_MTVAL = 0x343,

  MSTATUS_MIE = 1u << 3,
  MSTATUS_MPIE = 1u << 7,
  MSTATUS_MPP = 3u << 11,
};

void isa_reset(CPU_state *cpu, vaddr_t reset_vector) {
  *cpu = (CPU_state){.pc = reset_vector, .mstatus = MSTATUS_MPP};
}

bool csr_read(const CPU_state *cpu, uint32_t csr, word_t *value) {
  switch (csr) {
  // ysyx 身份 CSR 由地址编码标记为只读。
  case CSR_MVENDORID:
    *value = 0x79737978u;
    return true;
  case CSR_MARCHID:
    *value = 25080230u;
    return true;
  case CSR_MSTATUS:
    *value = cpu->mstatus;
    return true;
  case CSR_MTVEC:
    *value = cpu->mtvec;
    return true;
  case CSR_MEPC:
    *value = cpu->mepc;
    return true;
  case CSR_MCAUSE:
    *value = cpu->mcause;
    return true;
  case CSR_MTVAL:
    *value = cpu->mtval;
    return true;
  default:
    return false;
  }
}

bool csr_write(CPU_state *cpu, uint32_t csr, word_t value) {
  switch (csr) {
  case CSR_MSTATUS:
    // 只写 MIE 和 MPIE，MPP 固定为机器态。
    cpu->mstatus = (value & (MSTATUS_MIE | MSTATUS_MPIE)) | MSTATUS_MPP;
    return true;
  case CSR_MTVEC:
    // 清除模式位，仅使用直接入口。
    cpu->mtvec = value & ~UINT32_C(3);
    return true;
  case CSR_MEPC:
    cpu->mepc = value;
    return true;
  case CSR_MCAUSE:
    cpu->mcause = value;
    return true;
  case CSR_MTVAL:
    cpu->mtval = value;
    return true;
  default:
    return false;
  }
}

vaddr_t isa_raise_trap(CPU_state *cpu, word_t cause, vaddr_t epc) {
  cpu->mepc = epc;
  cpu->mcause = cause;
  cpu->mtval = 0;
  // 进入异常时保存中断使能状态，再关闭中断。
  if (cpu->mstatus & MSTATUS_MIE)
    cpu->mstatus |= MSTATUS_MPIE;
  else
    cpu->mstatus &= ~(word_t)MSTATUS_MPIE;
  cpu->mstatus &= ~(word_t)(MSTATUS_MIE | MSTATUS_MPP);
  cpu->mstatus |= MSTATUS_MPP;
  return cpu->mtvec;
}

vaddr_t isa_mret(CPU_state *cpu) {
  // mret 恢复中断使能状态，然后将 MPIE 置 1。
  if (cpu->mstatus & MSTATUS_MPIE)
    cpu->mstatus |= MSTATUS_MIE;
  else
    cpu->mstatus &= ~(word_t)MSTATUS_MIE;
  cpu->mstatus |= MSTATUS_MPIE;
  return cpu->mepc;
}
