#pragma once

#include <stdio.h>

#include <trace/trace.h>

FILE *insttrace_bin_open(const char *dir);
bool insttrace_bin_record(FILE *file, const rv_sim_retire_trace_t *retire, const LoadedModel *dut);
bool insttrace_bin_close(FILE *file);

typedef struct MemTrace MemTrace;

MemTrace *memtrace_open(const char *dir, const TraceMemoryTarget *targets, size_t count);
void memtrace_record(const MemTrace *trace, const rv_sim_retire_trace_t *retire);
bool memtrace_close(MemTrace *trace);

typedef struct RegTrace RegTrace;

RegTrace *regtrace_open(const char *dir, const TraceRegisterTarget *targets, size_t count,
                        const LoadedModel *dut);
void regtrace_record(RegTrace *trace, const rv_sim_retire_trace_t *retire);
bool regtrace_close(RegTrace *trace);

typedef struct FunTrace FunTrace;

FunTrace *funtrace_open(const char *dir, const char *elf_path);
void funtrace_record(FunTrace *trace, const rv_sim_retire_trace_t *retire);
bool funtrace_close(FunTrace *trace);

FILE *exctrace_open(const char *dir);
void exctrace_record(FILE *file, const rv_sim_retire_trace_t *retire);
bool exctrace_close(FILE *file);

static inline uint32_t retire_next_pc(const rv_sim_retire_trace_t *retire) {
  return retire->redirect_valid ? retire->redirect_target_pc : retire->pc + 4u;
}
