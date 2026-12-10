#pragma once

#include <model/model.h>

void watchpoint_add(const LoadedModel *dut, const char *source);
void watchpoint_delete(uint64_t id);
void watchpoint_print(void);
void watchpoint_clear(void);
