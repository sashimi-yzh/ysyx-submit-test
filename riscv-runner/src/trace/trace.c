#include "trace_internal.h"

#include <trace/insttrace.h>

#include <err.h>
#include <stdlib.h>

struct TraceOutputs {
  InstTrace *insttrace;
  FILE *insttrace_bin;
  MemTrace *memtrace;
  RegTrace *regtrace;
  FunTrace *funtrace;
  FILE *exctrace;
};

TraceOutputs *trace_open(const char *dir, const TraceOptions *options, const LoadedModel *dut) {
  TraceOutputs *trace = calloc(1, sizeof(*trace));
  if (!trace) err(EXIT_FAILURE, "allocate trace outputs");

  if (options->enable_insttrace) trace->insttrace = insttrace_open(dir, options->insttrace_depth);
  if (options->reg_count)
    trace->regtrace = regtrace_open(dir, options->regs, options->reg_count, dut);
  if (options->mem_count) trace->memtrace = memtrace_open(dir, options->mems, options->mem_count);
  if (options->enable_insttrace_bin) trace->insttrace_bin = insttrace_bin_open(dir);
  if (options->funtrace_elf) trace->funtrace = funtrace_open(dir, options->funtrace_elf);
  if (options->enable_exctrace) trace->exctrace = exctrace_open(dir);
  return trace;
}

void trace_record_before_difftest(const TraceOutputs *trace, const rv_sim_retire_trace_t *retire) {
  if (trace->insttrace) insttrace_record(trace->insttrace, retire);
  if (trace->funtrace) funtrace_record(trace->funtrace, retire);
  if (trace->exctrace) exctrace_record(trace->exctrace, retire);
}

bool trace_record_after_difftest(const TraceOutputs *trace, const rv_sim_retire_trace_t *retire,
                                 const LoadedModel *dut) {
  if (trace->insttrace_bin && !insttrace_bin_record(trace->insttrace_bin, retire, dut))
    return false;
  if (trace->regtrace) regtrace_record(trace->regtrace, retire);
  if (trace->memtrace) memtrace_record(trace->memtrace, retire);
  return true;
}

bool trace_close(TraceOutputs *trace) {
  // 汇总所有关闭结果，单个产物写入失败时也要关闭其余轨迹。
  bool ok = true;
  if (trace->insttrace) ok &= insttrace_close(trace->insttrace);
  if (trace->regtrace) ok &= regtrace_close(trace->regtrace);
  if (trace->memtrace) ok &= memtrace_close(trace->memtrace);
  if (trace->insttrace_bin) ok &= insttrace_bin_close(trace->insttrace_bin);
  if (trace->funtrace) ok &= funtrace_close(trace->funtrace);
  if (trace->exctrace) ok &= exctrace_close(trace->exctrace);
  free(trace);
  return ok;
}
