#pragma once

#include "host/memory.h"
#include "model/platform.h"
#include "verilator/bridge.h"

struct rv_sim_model {
  RtlModel *rtl;
  Memory memory;
  uint32_t pc;
  uint32_t gpr[CONFIG_GPR_COUNT];
  char *performance_path;
  bool execution_started;
};
