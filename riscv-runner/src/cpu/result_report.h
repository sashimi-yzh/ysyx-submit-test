#pragma once

#include "difftest.h"
#include <cpu/cpu.h>

// 退出时把原因和最后的退休记录打印出来，也留一份在 runner.log。
void log_test_result(const Runner *runner, const char *reason,
                     const DifftestFailure *failure);
