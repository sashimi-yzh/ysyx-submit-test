#include "cpu/decode.h"
#include "isa.h"
#include "memory/paddr.h"
#include "system/csr.h"

// 操作数类型决定读取哪些寄存器，以及如何拼出立即数。
typedef enum {
  TYPE_I,
  TYPE_U,
  TYPE_S,
  TYPE_R,
  TYPE_B,
  TYPE_J,
  TYPE_C, // CSR 指令把 rs1 字段当作立即数
  TYPE_N, // 无操作数
} OperandType;

typedef enum {
  CSR_WRITE,
  CSR_SET,
  CSR_CLEAR,
} CsrOp;

// RISC-V 同步异常原因码。
enum {
  EXC_INST_MISALIGNED = 0,
  EXC_INST_ACCESS = 1,
  EXC_ILLEGAL_INST = 2,
  EXC_BREAKPOINT = 3,
  EXC_LOAD_MISALIGNED = 4,
  EXC_LOAD_ACCESS = 5,
  EXC_STORE_MISALIGNED = 6,
  EXC_STORE_ACCESS = 7,
  EXC_ECALL_M = 11,
};

static inline word_t bits(word_t value, unsigned hi, unsigned lo) {
  return (value >> lo) & (UINT32_MAX >> (31 - (hi - lo)));
}

static inline word_t sext(word_t value, unsigned width) {
  // 用无符号运算完成二进制补码的符号扩展。
  const word_t sign = UINT32_C(1) << (width - 1);
  return (value ^ sign) - sign;
}

static bool decode_operand(const CPU_state *cpu, word_t inst, OperandType type,
                           unsigned *rd, word_t *src1, word_t *src2,
                           word_t *imm) {
  const unsigned rs1 = bits(inst, 19, 15);
  const unsigned rs2 = bits(inst, 24, 20);
  *rd = bits(inst, 11, 7);

  // RV32E 的非法寄存器编号在读取 GPR 和产生副作用之前拒绝。
  switch (type) {
  case TYPE_I:
    if (rs1 >= CONFIG_GPR_COUNT || *rd >= CONFIG_GPR_COUNT)
      return false;
    *src1 = cpu->gpr[rs1];
    *imm = sext(bits(inst, 31, 20), 12);
    break;
  case TYPE_U:
    if (*rd >= CONFIG_GPR_COUNT)
      return false;
    *imm = bits(inst, 31, 12) << 12;
    break;
  case TYPE_S:
    if (rs1 >= CONFIG_GPR_COUNT || rs2 >= CONFIG_GPR_COUNT)
      return false;
    *src1 = cpu->gpr[rs1];
    *src2 = cpu->gpr[rs2];
    *imm = (sext(bits(inst, 31, 25), 7) << 5) | bits(inst, 11, 7);
    break;
  case TYPE_R:
    if (rs1 >= CONFIG_GPR_COUNT || rs2 >= CONFIG_GPR_COUNT ||
        *rd >= CONFIG_GPR_COUNT)
      return false;
    *src1 = cpu->gpr[rs1];
    *src2 = cpu->gpr[rs2];
    break;
  case TYPE_B:
    if (rs1 >= CONFIG_GPR_COUNT || rs2 >= CONFIG_GPR_COUNT)
      return false;
    *src1 = cpu->gpr[rs1];
    *src2 = cpu->gpr[rs2];
    *imm = (sext(bits(inst, 31, 31), 1) << 12) | (bits(inst, 7, 7) << 11) |
           (bits(inst, 30, 25) << 5) | (bits(inst, 11, 8) << 1);
    break;
  case TYPE_J:
    if (*rd >= CONFIG_GPR_COUNT)
      return false;
    *imm = (sext(bits(inst, 31, 31), 1) << 20) | (bits(inst, 19, 12) << 12) |
           (bits(inst, 20, 20) << 11) | (bits(inst, 30, 21) << 1);
    break;
  case TYPE_C:
    if (*rd >= CONFIG_GPR_COUNT)
      return false;
    *imm = rs1;
    break;
  case TYPE_N:
    break;
  }
  return true;
}

static void raise_exception(Decode *s, word_t cause, word_t tval) {
  // 保留这条指令最先遇到的异常。
  if (s->exception.valid)
    return;
  s->exception.valid = true;
  s->exception.cause = cause;
  s->exception.tval = tval;
}

static void invalid_inst(Decode *s) {
  raise_exception(s, EXC_ILLEGAL_INST, s->isa.inst);
}

static void write_gpr(CPU_state *cpu, Decode *s, unsigned rd, word_t value) {
  // x0 恒为零，异常指令不提交寄存器写回。
  if (!s->exception.valid && rd != 0) {
    s->retire.gpr_we = true;
    s->retire.gpr_waddr = (uint8_t)rd;
    s->retire.gpr_wdata = value;
    cpu->gpr[rd] = value;
  }
}

static void exec_csr(CPU_state *cpu, Decode *s, CsrOp op, unsigned rd,
                     word_t source) {
  const word_t csr = bits(s->isa.inst, 31, 20);
  word_t old;
  if (!csr_read(cpu, csr, &old)) {
    invalid_inst(s);
    return;
  }
  // 置位和清位指令的 rs1 或 zimm 编码为零时只读 CSR。
  if (op == CSR_WRITE || bits(s->isa.inst, 19, 15) != 0) {
    word_t value = source;
    switch (op) {
    case CSR_WRITE:
      break;
    case CSR_SET:
      value = old | source;
      break;
    case CSR_CLEAR:
      value = old & ~source;
      break;
    }
    if (!csr_write(cpu, csr, value)) {
      invalid_inst(s);
      return;
    }
  }
  write_gpr(cpu, s, rd, old);
}

static bool read_bus(AddressSpace *space, Decode *s, paddr_t addr, unsigned len,
                     MemPermission permission, word_t *data) {
  RegionKind kind;
  if (!paddr_read(space, addr, len, permission, data, &kind))
    return false;
  // MMIO 访问由 runner 同步到参考模型，避免重复访问宿主设备。
  if (kind == REGION_MMIO)
    s->retire.skip_difftest = true;
  return true;
}

static word_t load(AddressSpace *space, Decode *s, vaddr_t addr, unsigned len) {
  if (addr & (len - 1)) {
    raise_exception(s, EXC_LOAD_MISALIGNED, addr);
    return 0;
  }

  word_t data;
  if (!read_bus(space, s, addr, len, MEM_READ, &data)) {
    raise_exception(s, EXC_LOAD_ACCESS, addr);
    return 0;
  }
  s->retire.mem_op = RV_SIM_MEM_READ;
  s->retire.mem_size = (uint8_t)len;
  s->retire.mem_addr = addr;
  s->retire.mem_data = data;
  return data;
}

static void store(AddressSpace *space, Decode *s, vaddr_t addr, unsigned len,
                  word_t data) {
  if (addr & (len - 1)) {
    raise_exception(s, EXC_STORE_MISALIGNED, addr);
    return;
  }

  RegionKind kind;
  if (!paddr_write(space, addr, len, data, &kind)) {
    raise_exception(s, EXC_STORE_ACCESS, addr);
    return;
  }
  if (kind == REGION_MMIO)
    s->retire.skip_difftest = true;
  s->retire.mem_op = RV_SIM_MEM_WRITE;
  s->retire.mem_size = (uint8_t)len;
  s->retire.mem_addr = addr;
  s->retire.mem_data = data;
}

static bool jump(Decode *s, vaddr_t target) {
  if (target & 3u) {
    raise_exception(s, EXC_INST_MISALIGNED, target);
    return false;
  }
  s->dnpc = target;
  return true;
}

static void decode_exec(CPU_state *cpu, AddressSpace *space, Decode *s) {
  const word_t inst = s->isa.inst;
  const unsigned shamt = bits(inst, 24, 20);

// 第一条匹配的规则负责译码和执行，未命中则触发非法指令异常。
#define INSTPAT(pattern, name, type, ...)                                      \
  do {                                                                         \
    uint64_t key, mask, shift;                                                 \
    pattern_decode(pattern, sizeof(pattern) - 1, &key, &mask, &shift);         \
    if ((((uint64_t)inst >> shift) & mask) == key) {                           \
      unsigned rd = 0;                                                         \
      word_t src1 = 0, src2 = 0, imm = 0;                                      \
      if (decode_operand(cpu, inst, TYPE_##type, &rd, &src1, &src2, &imm)) {   \
        __VA_ARGS__;                                                           \
      } else {                                                                 \
        invalid_inst(s);                                                       \
      }                                                                        \
      return;                                                                  \
    }                                                                          \
  } while (0)

  // 高位立即数和跳转。JALR 清除目标地址最低位。
  INSTPAT("??????? ????? ????? ??? ????? 01101 11", lui, U,
          write_gpr(cpu, s, rd, imm));
  INSTPAT("??????? ????? ????? ??? ????? 00101 11", auipc, U,
          write_gpr(cpu, s, rd, s->pc + imm));
  INSTPAT("??????? ????? ????? ??? ????? 11011 11", jal, J,
          if (jump(s, s->pc + imm)) write_gpr(cpu, s, rd, s->snpc));
  INSTPAT("??????? ????? ????? 000 ????? 11001 11", jalr, I,
          if (jump(s, (src1 + imm) & ~UINT32_C(1)))
              write_gpr(cpu, s, rd, s->snpc));
  // 条件不满足时沿用顺序下一地址。
  INSTPAT("??????? ????? ????? 000 ????? 11000 11", beq, B,
          if (src1 == src2) jump(s, s->pc + imm));
  INSTPAT("??????? ????? ????? 001 ????? 11000 11", bne, B,
          if (src1 != src2) jump(s, s->pc + imm));
  INSTPAT("??????? ????? ????? 100 ????? 11000 11", blt, B,
          if ((int32_t)src1 < (int32_t)src2) jump(s, s->pc + imm));
  INSTPAT("??????? ????? ????? 101 ????? 11000 11", bge, B,
          if ((int32_t)src1 >= (int32_t)src2) jump(s, s->pc + imm));
  INSTPAT("??????? ????? ????? 110 ????? 11000 11", bltu, B,
          if (src1 < src2) jump(s, s->pc + imm));
  INSTPAT("??????? ????? ????? 111 ????? 11000 11", bgeu, B,
          if (src1 >= src2) jump(s, s->pc + imm));
  // 读取后按指令扩展结果，写入宽度决定取源寄存器的几个低字节。
  INSTPAT("??????? ????? ????? 000 ????? 00000 11", lb, I,
          write_gpr(cpu, s, rd, sext(load(space, s, src1 + imm, 1), 8)));
  INSTPAT("??????? ????? ????? 001 ????? 00000 11", lh, I,
          write_gpr(cpu, s, rd, sext(load(space, s, src1 + imm, 2), 16)));
  INSTPAT("??????? ????? ????? 010 ????? 00000 11", lw, I,
          write_gpr(cpu, s, rd, load(space, s, src1 + imm, 4)));
  INSTPAT("??????? ????? ????? 100 ????? 00000 11", lbu, I,
          write_gpr(cpu, s, rd, load(space, s, src1 + imm, 1)));
  INSTPAT("??????? ????? ????? 101 ????? 00000 11", lhu, I,
          write_gpr(cpu, s, rd, load(space, s, src1 + imm, 2)));
  INSTPAT("??????? ????? ????? 000 ????? 01000 11", sb, S,
          store(space, s, src1 + imm, 1, src2));
  INSTPAT("??????? ????? ????? 001 ????? 01000 11", sh, S,
          store(space, s, src1 + imm, 2, src2));
  INSTPAT("??????? ????? ????? 010 ????? 01000 11", sw, S,
          store(space, s, src1 + imm, 4, src2));
  // 立即数移位量取自指令，同时按 funct7 区分操作。
  INSTPAT("??????? ????? ????? 000 ????? 00100 11", addi, I,
          write_gpr(cpu, s, rd, src1 + imm));
  INSTPAT("??????? ????? ????? 010 ????? 00100 11", slti, I,
          write_gpr(cpu, s, rd, (int32_t)src1 < (int32_t)imm));
  INSTPAT("??????? ????? ????? 011 ????? 00100 11", sltiu, I,
          write_gpr(cpu, s, rd, src1 < imm));
  INSTPAT("??????? ????? ????? 100 ????? 00100 11", xori, I,
          write_gpr(cpu, s, rd, src1 ^ imm));
  INSTPAT("??????? ????? ????? 110 ????? 00100 11", ori, I,
          write_gpr(cpu, s, rd, src1 | imm));
  INSTPAT("??????? ????? ????? 111 ????? 00100 11", andi, I,
          write_gpr(cpu, s, rd, src1 & imm));
  INSTPAT("0000000 ????? ????? 001 ????? 00100 11", slli, I,
          write_gpr(cpu, s, rd, src1 << shamt));
  INSTPAT("0000000 ????? ????? 101 ????? 00100 11", srli, I,
          write_gpr(cpu, s, rd, src1 >> shamt));
  INSTPAT("0100000 ????? ????? 101 ????? 00100 11", srai, I,
          write_gpr(cpu, s, rd, (word_t)((int32_t)src1 >> shamt)));
  // 寄存器移位量只取低 5 位。
  INSTPAT("0000000 ????? ????? 000 ????? 01100 11", add, R,
          write_gpr(cpu, s, rd, src1 + src2));
  INSTPAT("0100000 ????? ????? 000 ????? 01100 11", sub, R,
          write_gpr(cpu, s, rd, src1 - src2));
  INSTPAT("0000000 ????? ????? 001 ????? 01100 11", sll, R,
          write_gpr(cpu, s, rd, src1 << (src2 & 31)));
  INSTPAT("0000000 ????? ????? 010 ????? 01100 11", slt, R,
          write_gpr(cpu, s, rd, (int32_t)src1 < (int32_t)src2));
  INSTPAT("0000000 ????? ????? 011 ????? 01100 11", sltu, R,
          write_gpr(cpu, s, rd, src1 < src2));
  INSTPAT("0000000 ????? ????? 100 ????? 01100 11", xor, R,
          write_gpr(cpu, s, rd, src1 ^ src2));
  INSTPAT("0000000 ????? ????? 101 ????? 01100 11", srl, R,
          write_gpr(cpu, s, rd, src1 >> (src2 & 31)));
  INSTPAT("0100000 ????? ????? 101 ????? 01100 11", sra, R,
          write_gpr(cpu, s, rd, (word_t)((int32_t)src1 >> (src2 & 31))));
  INSTPAT("0000000 ????? ????? 110 ????? 01100 11", or, R,
          write_gpr(cpu, s, rd, src1 | src2));
  INSTPAT("0000000 ????? ????? 111 ????? 01100 11", and, R,
          write_gpr(cpu, s, rd, src1 & src2));
  // FENCE 在单线程、顺序执行的模型中无需额外动作。
  INSTPAT("??????? ????? ????? 000 ????? 00011 11", fence, N, (void)0);
  // FENCE.I 按退休 ABI 记录为指向 PC+4 的改道，与 RTL 提交行为一致。
  INSTPAT("??????? ????? ????? 001 ????? 00011 11", fence_i, N, {
    s->retire.redirect_valid = true;
    s->retire.redirect_target_pc = s->snpc;
  });
  // 寄存器和立即数形式共用 CSR 的权限检查、更新及旧值写回。
  INSTPAT("??????? ????? ????? 001 ????? 11100 11", csrrw, I,
          exec_csr(cpu, s, CSR_WRITE, rd, src1));
  INSTPAT("??????? ????? ????? 010 ????? 11100 11", csrrs, I,
          exec_csr(cpu, s, CSR_SET, rd, src1));
  INSTPAT("??????? ????? ????? 011 ????? 11100 11", csrrc, I,
          exec_csr(cpu, s, CSR_CLEAR, rd, src1));
  INSTPAT("??????? ????? ????? 101 ????? 11100 11", csrrwi, C,
          exec_csr(cpu, s, CSR_WRITE, rd, imm));
  INSTPAT("??????? ????? ????? 110 ????? 11100 11", csrrsi, C,
          exec_csr(cpu, s, CSR_SET, rd, imm));
  INSTPAT("??????? ????? ????? 111 ????? 11100 11", csrrci, C,
          exec_csr(cpu, s, CSR_CLEAR, rd, imm));
  // EBREAK 在模型中触发断点异常，runner 据此判断程序退出。
  INSTPAT("0000000 00000 00000 000 00000 11100 11", ecall, N,
          raise_exception(s, EXC_ECALL_M, 0));
  INSTPAT("0000000 00001 00000 000 00000 11100 11", ebreak, N,
          raise_exception(s, EXC_BREAKPOINT, 0));
  INSTPAT("0011000 00010 00000 000 00000 11100 11", mret, N, {
    if ((cpu->mepc & 3u) != 0)
      raise_exception(s, EXC_INST_MISALIGNED, cpu->mepc);
    else
      s->dnpc = isa_mret(cpu);
  });
  invalid_inst(s);
#undef INSTPAT
}

void isa_exec_once(CPU_state *cpu, AddressSpace *space, Decode *s) {
  // 指令地址须按 4 字节对齐，对齐后才走物理取指。
  word_t inst;
  if (s->pc & 3u) {
    raise_exception(s, EXC_INST_MISALIGNED, s->pc);
  } else if (!read_bus(space, s, s->pc, 4, MEM_EXECUTE, &inst)) {
    raise_exception(s, EXC_INST_ACCESS, s->pc);
  } else {
    s->isa.inst = inst;
    decode_exec(cpu, space, s);
  }
  s->retire.pc = s->pc;
  s->retire.instr = s->isa.inst;
  if (s->exception.valid) {
    // 记录异常入口和 CSR，清除本条指令的写回与访存标记。
    s->retire.trap_taken = true;
    s->dnpc = isa_raise_trap(cpu, s->exception.cause, s->pc);
    cpu->mtval = s->exception.tval;
    s->retire.gpr_we = false;
    s->retire.mem_op = RV_SIM_MEM_NONE;
  }
  if (s->dnpc != s->snpc) {
    s->retire.redirect_valid = true;
    s->retire.redirect_target_pc = s->dnpc;
  }
  s->retire.csr = (rv_sim_csr_state_t){
      .mstatus = cpu->mstatus,
      .mtvec = cpu->mtvec,
      .mepc = cpu->mepc,
      .mcause = cpu->mcause,
      .mtval = cpu->mtval,
  };
}
