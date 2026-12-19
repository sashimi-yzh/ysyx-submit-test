/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
***************************************************************************************/

#include "local-include/reg.h"
#include <cpu/cpu.h>
#include <cpu/ifetch.h>
#include <cpu/decode.h>

//ftrace
extern void ftrace_call(uint32_t pc, uint32_t target);
extern void ftrace_ret(uint32_t pc);

#define R(i) gpr(i)
#define Mr vaddr_read
#define Mw vaddr_write

enum {
  TYPE_I, TYPE_U, TYPE_S,
  TYPE_N,
  TYPE_J,
  TYPE_R,
  TYPE_B,
};

#define src1R() do { *src1 = R(rs1); } while (0)
#define src2R() do { *src2 = R(rs2); } while (0)
#define immI()  do { *imm = SEXT(BITS(i, 31, 20), 12); } while (0)
#define immU()  do { *imm = SEXT(BITS(i, 31, 12), 20) << 12; } while (0)
#define immS()  do { *imm = (SEXT(BITS(i, 31, 25), 7) << 5) | BITS(i, 11, 7); } while (0)
#define immJ()  do { *imm = (SEXT(BITS(i, 31, 31), 1) << 20) | (BITS(i, 30, 21) << 1)  | (BITS(i, 20, 20) << 11) | (BITS(i, 19, 12) << 12);} while (0)
#define immB()  do { *imm = (SEXT(BITS(i, 31, 31), 1) << 12) | (BITS(i, 7, 7) << 11) | (BITS(i, 30, 25) << 5) |(BITS(i, 11, 8) << 1);} while (0)

static void decode_operand(Decode *s, int *rd, uint32_t *src1, uint32_t *src2, uint32_t *imm, int type) {
  uint32_t i = s->isa.inst;
  int rs1 = BITS(i, 19, 15);
  int rs2 = BITS(i, 24, 20);
  *rd     = BITS(i, 11, 7);
  switch (type) {
    case TYPE_I: src1R();          immI(); break;
    case TYPE_U:                   immU(); break;
    case TYPE_S: src1R(); src2R(); immS(); break;
    case TYPE_N:                           break;
    case TYPE_J:                   immJ(); break;
    case TYPE_R: src1R(); src2R();         break;
    case TYPE_B: src1R(); src2R(); immB(); break;
    default: panic("unsupported type = %d", type);
  }
}

static bool csr_read_only_value(uint32_t addr, uint32_t *value) {
  switch (addr) {
    case 0xf11: *value = 0x79737978; return true;  // mvendorid: "ysyx"
    case 0xf12: *value = 0x017f270c; return true;  // marchid: 25110284
    default: return false;
  }
}

static uint32_t *csr_writable_reg(uint32_t addr) {
  switch (addr) {
    case 0x300: return &cpu.mstatus;
    case 0x305: return &cpu.mtvec;
    case 0x341: return &cpu.mepc;
    case 0x342: return &cpu.mcause;
    default: panic("Unimplemented CSR address: 0x%x", addr);
  }
  return NULL;
}

static int decode_exec(Decode *s) {
  s->dnpc = s->snpc;

#define INSTPAT_INST(s) ((s)->isa.inst)
#define INSTPAT_MATCH(s, name, type, ...) { \
  int rd = 0; \
  uint32_t src1 = 0, src2 = 0, imm = 0; \
  decode_operand(s, &rd, &src1, &src2, &imm, concat(TYPE_, type)); \
  __VA_ARGS__ ;}      //可变参数宏，用来接收指令具体的执行动作代码

  INSTPAT_START();

  // 高位立即数
  INSTPAT("??????? ????? ????? ??? ????? 01101 11", lui   , U, R(rd) = imm);
  INSTPAT("??????? ????? ????? ??? ????? 00101 11", auipc , U, R(rd) = s->pc + imm);

  // 加减法
  INSTPAT("0000000 ????? ????? 000 ????? 01100 11", add   , R, R(rd) = src1 + src2);
  INSTPAT("??????? ????? ????? 000 ????? 00100 11", addi  , I, R(rd) = src1 + imm);
  INSTPAT("0100000 ????? ????? 000 ????? 01100 11", sub   , R, R(rd) = src1 - src2);

  // 比较置位：有符号、无符号
  INSTPAT("0000000 ????? ????? 010 ????? 01100 11", slt   , R, R(rd) = ((int32_t)src1 < (int32_t)src2));
  INSTPAT("??????? ????? ????? 010 ????? 00100 11", slti  , I, R(rd) = ((int32_t)src1 < (int32_t)imm));
  INSTPAT("0000000 ????? ????? 011 ????? 01100 11", sltu  , R, R(rd) = ((uint32_t)src1 < (uint32_t)src2));
  INSTPAT("??????? ????? ????? 011 ????? 00100 11", sltiu , I, R(rd) = ((uint32_t)src1 < (uint32_t)imm));

  // 按位逻辑
  INSTPAT("0000000 ????? ????? 111 ????? 01100 11", and   , R, R(rd) = src1 & src2);
  INSTPAT("??????? ????? ????? 111 ????? 00100 11", andi  , I, R(rd) = src1 & imm);
  INSTPAT("0000000 ????? ????? 110 ????? 01100 11", or    , R, R(rd) = src1 | src2);
  INSTPAT("??????? ????? ????? 110 ????? 00100 11", ori   , I, R(rd) = src1 | imm);
  INSTPAT("0000000 ????? ????? 100 ????? 01100 11", xor   , R, R(rd) = src1 ^ src2);
  INSTPAT("??????? ????? ????? 100 ????? 00100 11", xori  , I, R(rd) = src1 ^ imm);

  // 移位：左移、逻辑右移、算术右移
  INSTPAT("0000000 ????? ????? 001 ????? 01100 11", sll   , R, R(rd) = src1 << BITS(src2, 4, 0));
  INSTPAT("0000000 ????? ????? 001 ????? 00100 11", slli  , I, R(rd) = src1 << BITS(imm, 5, 0));
  INSTPAT("0000000 ????? ????? 101 ????? 01100 11", srl   , R, R(rd) = src1 >> BITS(src2, 4, 0));
  INSTPAT("0000000 ????? ????? 101 ????? 00100 11", srli  , I, R(rd) = src1 >> BITS(imm, 5, 0));
  INSTPAT("0100000 ????? ????? 101 ????? 01100 11", sra   , R, R(rd) = (int32_t)src1 >> BITS(src2, 4, 0));
  INSTPAT("0100000 ????? ????? 101 ????? 00100 11", srai  , I, R(rd) = (int32_t)src1 >> BITS(imm, 5, 0));

  // 加载：按字节、半字、字排列
  INSTPAT("??????? ????? ????? 000 ????? 00000 11", lb    , I, R(rd) = SEXT(Mr(src1 + imm, 1), 8));
  INSTPAT("??????? ????? ????? 100 ????? 00000 11", lbu   , I, R(rd) = Mr(src1 + imm, 1));
  INSTPAT("??????? ????? ????? 001 ????? 00000 11", lh    , I, R(rd) = SEXT(Mr(src1 + imm, 2), 16));
  INSTPAT("??????? ????? ????? 101 ????? 00000 11", lhu   , I, R(rd) = Mr(src1 + imm, 2));
  INSTPAT("??????? ????? ????? 010 ????? 00000 11", lw    , I, R(rd) = Mr(src1 + imm, 4));

  // 存储
  INSTPAT("??????? ????? ????? 000 ????? 01000 11", sb    , S, Mw(src1 + imm, 1, src2));
  INSTPAT("??????? ????? ????? 001 ????? 01000 11", sh    , S, Mw(src1 + imm, 2, src2));
  INSTPAT("??????? ????? ????? 010 ????? 01000 11", sw    , S, Mw(src1 + imm, 4, src2));

  // 条件分支：相等、有符号比较、无符号比较
  INSTPAT("??????? ????? ????? 000 ????? 11000 11", beq   , B, if (src1 == src2) s->dnpc = s->pc + imm);
  INSTPAT("??????? ????? ????? 001 ????? 11000 11", bne   , B, if (src1 != src2) s->dnpc = s->pc + imm);
  INSTPAT("??????? ????? ????? 100 ????? 11000 11", blt   , B, if ((int32_t)src1 <  (int32_t)src2) s->dnpc = s->pc + imm);
  INSTPAT("??????? ????? ????? 101 ????? 11000 11", bge   , B, if ((int32_t)src1 >= (int32_t)src2) s->dnpc = s->pc + imm);
  INSTPAT("??????? ????? ????? 110 ????? 11000 11", bltu  , B, if ((uint32_t)src1 <  (uint32_t)src2) s->dnpc = s->pc + imm);
  INSTPAT("??????? ????? ????? 111 ????? 11000 11", bgeu  , B, if ((uint32_t)src1 >= (uint32_t)src2) s->dnpc = s->pc + imm);

  // 跳转并保存返回地址
  INSTPAT("??????? ????? ????? ??? ????? 11011 11", jal   , J, {
#ifdef CONFIG_FTRACE
    if (rd == 1) ftrace_call(s->pc, s->pc + imm);
#endif
    R(rd) = s->pc + 4;
    s->dnpc = s->pc + imm;
  });
  INSTPAT("??????? ????? ????? 000 ????? 11001 11", jalr  , I, {
    vaddr_t target = (src1 + imm) & ~1;
#ifdef CONFIG_FTRACE
    int rs1_idx = BITS(s->isa.inst, 19, 15);

    if (rd == 1) {
      ftrace_call(s->pc, target);
    } else if (rd == 0 && rs1_idx == 1) {
      ftrace_ret(s->pc);
    }
#endif
    R(rd) = s->pc + 4;
    s->dnpc = target;
  });

  // 乘法：低 32 位和三种高 32 位
  INSTPAT("0000001 ????? ????? 000 ????? 01100 11", mul   , R, R(rd) = src1 * src2);
  INSTPAT("0000001 ????? ????? 001 ????? 01100 11", mulh  , R, R(rd) = ((int64_t)(int32_t)src1 * (int64_t)(int32_t)src2) >> 32);
  INSTPAT("0000001 ????? ????? 010 ????? 01100 11", mulhsu, R, R(rd) = ((int64_t)(int32_t)src1 * (int64_t)(uint32_t)src2) >> 32);
  INSTPAT("0000001 ????? ????? 011 ????? 01100 11", mulhu , R, R(rd) = ((uint64_t)(uint32_t)src1 * (uint64_t)(uint32_t)src2) >> 32);

  // 除法与取余
  INSTPAT("0000001 ????? ????? 100 ????? 01100 11", div   , R,
    if (src2 == 0) {
      R(rd) = -1;
    } else if (src1 == 0x80000000 && src2 == 0xFFFFFFFF) {
      R(rd) = 0x80000000;
    } else {
      R(rd) = (int32_t)src1 / (int32_t)src2;
    });
  INSTPAT("0000001 ????? ????? 101 ????? 01100 11", divu  , R, R(rd) = (src2 == 0) ? 0xFFFFFFFFu : (uint32_t)src1 / (uint32_t)src2);
  INSTPAT("0000001 ????? ????? 110 ????? 01100 11", rem   , R,
    if (src2 == 0) {
      R(rd) = src1;
    } else if (src1 == 0x80000000 && src2 == 0xFFFFFFFF) {
      R(rd) = 0;
    } else {
      R(rd) = (int32_t)src1 % (int32_t)src2;
    });
  INSTPAT("0000001 ????? ????? 111 ????? 01100 11", remu  , R, R(rd) = (src2 == 0) ? src1 : (uint32_t)src1 % (uint32_t)src2);

  // 内存屏障
  INSTPAT("??????? ????? ????? ??? ????? 00011 11", fence , N, /* do nothing */);

  // CSR 读写与置位
  INSTPAT("??????? ????? ????? 001 ????? 11100 11", csrrw , I, {
    uint32_t csr_addr = BITS(s->isa.inst, 31, 20);
    uint32_t old_val;
    if (csr_read_only_value(csr_addr, &old_val)) {
      if (src1 != 0)
        panic("Write to read-only CSR 0x%x at PC " FMT_WORD, csr_addr, s->pc);
    } else {
      uint32_t *csr_reg = csr_writable_reg(csr_addr);
      old_val = *csr_reg;
      *csr_reg = src1;
    }
    R(rd) = old_val;
  });
  INSTPAT("??????? ????? ????? 010 ????? 11100 11", csrrs , I, {
    uint32_t csr_addr = BITS(s->isa.inst, 31, 20);
    uint32_t old_val;
    if (csr_read_only_value(csr_addr, &old_val)) {
      if (src1 != 0)
        panic("Set bits in read-only CSR 0x%x at PC " FMT_WORD, csr_addr, s->pc);
    } else {
      uint32_t *csr_reg = csr_writable_reg(csr_addr);
      old_val = *csr_reg;
      *csr_reg = old_val | src1;
    }
    R(rd) = old_val;
  });

  // 异常、断点与异常返回
  INSTPAT("0000000 00000 00000 000 00000 11100 11", ecall , I, s->dnpc = isa_raise_intr(11, s->pc));
  INSTPAT("0000000 00001 00000 000 00000 11100 11", ebreak, N, NEMUTRAP(s->pc, R(10)));
  INSTPAT("0011000 00010 00000 000 00000 11100 11", mret  , N,
#ifdef CONFIG_ETRACE
    printf("\33[1;35m[etrace] MRET: return to mepc = 0x%08x\33[0m\n", cpu.mepc);
#endif
    s->dnpc = cpu.mepc;);

  // 未匹配的指令，必须放在最后
  INSTPAT("??????? ????? ????? ??? ????? ????? ??", inv   , N, INV(s->pc));

  INSTPAT_END();

  R(0) = 0;
  return 0;
}

int isa_exec_once(Decode *s) {
  s->isa.inst = inst_fetch(&s->snpc, 4);
  return decode_exec(s);
}
