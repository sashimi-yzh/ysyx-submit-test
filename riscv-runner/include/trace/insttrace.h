#pragma once

#include <stdbool.h>

#include "riscv_sim_api.h"

enum { DEFAULT_INSTTRACE_DEPTH = 1024 };

typedef struct InstTrace InstTrace;

bool insttrace_parse_depth(const char *text, size_t *depth);
// depth 为 0 时使用模块的默认深度。
InstTrace *insttrace_open(const char *dir, size_t depth);
void insttrace_record(InstTrace *trace, const rv_sim_retire_trace_t *retire);
bool insttrace_close(InstTrace *trace);
