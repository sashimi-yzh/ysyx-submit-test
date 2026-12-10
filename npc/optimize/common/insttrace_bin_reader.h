#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "riscv_insttrace_bin.h"

typedef struct {
  uint32_t pc;
  uint32_t target;
  uint8_t kind;
  bool taken;
} TraceRecord;

FILE *trace_open(const char *path);
bool trace_next(FILE *trace, TraceRecord *record);
