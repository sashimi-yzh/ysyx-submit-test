#pragma once

#include <stdint.h>

enum { DISASM_TEXT_SIZE = 192 };

void init_disasm(void);
void close_disasm(void);
void disassemble(char text[DISASM_TEXT_SIZE], uint32_t pc, uint32_t instr);
