/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

// Adapted from the RV32 path in NJU-ProjectN/nemu src/utils/disasm.c (e69f07f).
#include <utils/disasm.h>

#include <capstone/capstone.h>
#include <err.h>
#include <inttypes.h>

#include <utils/host.h>

static csh handle;

void init_disasm(void) {
  cs_err rc = cs_open(CS_ARCH_RISCV, CS_MODE_RISCV32, &handle);
  if (rc != CS_ERR_OK) errx(EXIT_FAILURE, "initialize Capstone: %s", cs_strerror(rc));
}

void close_disasm(void) {
  cs_close(&handle);
}

void disassemble(char text[DISASM_TEXT_SIZE], uint32_t pc, uint32_t instr) {
  uint8_t code[sizeof(instr)];
  write_le(code, sizeof(code), instr);
  cs_insn *insn;
  size_t count = cs_disasm(handle, code, sizeof(code), pc, 1, &insn);
  // 非法指令也会出现在诊断里，解码失败时用 .word 保留原始编码。
  if (count == 0) {
    snprintf(text, DISASM_TEXT_SIZE, ".word 0x%08" PRIx32, instr);
    return;
  }
  snprintf(text, DISASM_TEXT_SIZE, "%s%s%s", insn->mnemonic,
           insn->op_str[0] ? "\t" : "", insn->op_str);
  cs_free(insn, count);
}
