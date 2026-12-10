#include "verilator/performance_report.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
  char value[64];
} RatioText;

static RatioText format_ratio(long double numerator, uint64_t denominator, bool percent) {
  // 没有样本的比率显示为短横线。
  RatioText text = {"-"};
  if (denominator != 0)
    snprintf(text.value, sizeof(text.value), "%.4Lg%s",
             numerator / denominator * (percent ? 100 : 1), percent ? "%" : "");
  return text;
}

// 指令占比以全部退休指令为分母，停顿以本类退休指令数为分母。
static void print_instruction_row(FILE *stream, const char *name, uint64_t count, uint64_t total,
                                  long double id, long double ex, long double mem, long double wb) {
  fprintf(stream, "%-9s %10s %9s %9s %9s %9s\n", name, format_ratio(count, total, true).value,
          format_ratio(id, count, false).value, format_ratio(ex, count, false).value,
          format_ratio(mem, count, false).value, format_ratio(wb, count, false).value);
}

// 就绪延迟按响应数平均，通道等待按总仿真周期计算百分比。
static void print_memory_row(FILE *stream, const char *name, const MemoryPerformanceCounters *m,
                             uint64_t cycles) {
  fprintf(stream, "%-9s %14s %14s %14s\n", name,
          format_ratio(m->latency_cycle_sum, m->response_count, false).value,
          format_ratio((long double)m->request_stall_cycle_count * 100, cycles, false).value,
          format_ratio((long double)m->response_stall_cycle_count * 100, cycles, false).value);
}

static bool print_terminal_ipc(FILE *stream, const PerformanceCounters *c) {
  fprintf(stream, "npc IPC: %s\n", format_ratio(c->instret_count, c->cycle_count, false).value);
  return ferror(stream) == 0;
}

static bool print_performance_log(FILE *stream, const PerformanceCounters *c) {
  fprintf(stream, "npc | IPC %s | instret %" PRIu64 " | cycle %" PRIu64 " | redirect %" PRIu64 "\n",
          format_ratio(c->instret_count, c->cycle_count, false).value, c->instret_count,
          c->cycle_count, c->redirect_count);

  fprintf(stream,
          "\nLocal stall (cyc/inst)\nIF stall %s cyc/inst\n"
          "%-9s %10s %9s %9s %9s %9s\n",
          format_ratio(c->if_local_stall_cycle_count, c->instret_count, false).value, "class",
          "share", "ID", "EX", "MEM", "WB");
  long double id = 0, ex = 0, mem = 0, wb = 0;
  for (unsigned i = 0; i < PERF_CLASS_COUNT; ++i) {
    const ClassPerformanceCounters *cl = &c->classes[i];
    id += cl->id_local_stall_cycle_count;
    ex += cl->ex_local_stall_cycle_count;
    mem += cl->mem_local_stall_cycle_count;
    wb += cl->wb_local_stall_cycle_count;
  }
  print_instruction_row(stream, "all", c->instret_count, c->instret_count, id, ex, mem, wb);
  static const char *const names[] = {"compute", "load",   "store", "branch",
                                      "jump",    "system", "other"};
  for (unsigned i = 0; i < PERF_CLASS_COUNT; ++i) {
    const ClassPerformanceCounters *cl = &c->classes[i];
    if (cl->instret_count == 0) continue;
    print_instruction_row(stream, names[i], cl->instret_count, c->instret_count,
                          cl->id_local_stall_cycle_count, cl->ex_local_stall_cycle_count,
                          cl->mem_local_stall_cycle_count, cl->wb_local_stall_cycle_count);
  }

  fprintf(stream, "\n%-9s %14s %14s %14s\n", "Memory", "ready lat(cyc)", "req stall(%)",
          "rsp stall(%)");
  print_memory_row(stream, "imem", &c->imem, c->cycle_count);
  print_memory_row(stream, "dmem", &c->dmem, c->cycle_count);

  return ferror(stream) == 0;
}

void write_performance_report(const char *path, const PerformanceCounters *counters) {
  fputc('\n', stdout);
  if (!print_terminal_ipc(stdout, counters) || fflush(stdout) != 0) abort();

  FILE *file = fopen(path, "w");
  if (!file) {
    perror(path);
    abort();
  }
  const bool written = print_performance_log(file, counters);
  if (fclose(file) != 0 || !written) abort();
}
