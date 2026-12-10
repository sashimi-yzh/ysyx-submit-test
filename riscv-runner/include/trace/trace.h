#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <model/model.h>

typedef struct {
  const char *name;
  rv_sim_reg_kind_t kind;
  uint32_t index;
} TraceRegisterTarget;

typedef struct {
  uint64_t begin;
  uint64_t end; // 区间为 [begin, end)，最后一个字节在 end - 1。
} TraceMemoryTarget;

typedef struct {
  bool enable_insttrace;
  bool enable_insttrace_bin;
  bool enable_exctrace;
  TraceRegisterTarget *regs;
  size_t reg_count;
  TraceMemoryTarget *mems;
  size_t mem_count;
  const char *funtrace_elf;
  size_t insttrace_depth;
} TraceOptions;

typedef struct TraceOutputs TraceOutputs;

TraceOutputs *trace_open(const char *dir, const TraceOptions *options, const LoadedModel *dut);
void trace_record_before_difftest(const TraceOutputs *trace, const rv_sim_retire_trace_t *retire);
bool trace_record_after_difftest(const TraceOutputs *trace, const rv_sim_retire_trace_t *retire,
                                 const LoadedModel *dut);
bool trace_close(TraceOutputs *trace);
