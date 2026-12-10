#pragma once

#include <stdbool.h>

#include <model/model.h>

typedef struct {
  const char *reason;
  const char *diagnostic; // REF 没有退休记录时，用这段话说明原因。
  rv_sim_retire_trace_t retire;
  const char *field; // 两边都有退休记录时，指出第一处不同。
  uint64_t dut_value;
  uint64_t ref_value;
} DifftestFailure;

// 让 REF 跟进 DUT 的一条指令。返回 false 时，failure 里有失败原因。
bool difftest_step(const LoadedModel *ref, const rv_sim_retire_trace_t *dut,
                   DifftestFailure *failure);
