#pragma once

#include <cpu/cpu.h>

void sdb_set_batch_mode(void);
void sdb_mainloop(Runner *runner);
// 检查完所有观察点后，返回这一步是否该停下来。
bool watchpoint_check(const LoadedModel *dut);
