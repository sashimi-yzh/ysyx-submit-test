#pragma once

#include <signal.h>

#include <trace/trace.h>

typedef enum {
  TEST_PASS = 0,
  TEST_FAIL = 1,
  TEST_INTERRUPTED = 130,
  TEST_RUNNING
} TestStatus;

// Runner 保存模拟的执行状态。模型和轨迹由 monitor 创建和释放。
typedef struct {
  LoadedModel *dut;
  LoadedModel *ref; // 没有指定 --ref 时，只运行 DUT。
  TraceOutputs *trace;
  const volatile sig_atomic_t *interrupt;
  TestStatus status;
  bool has_retire; // 第一条指令退休前，last_retire 还没有内容。
  rv_sim_retire_trace_t last_retire;
} Runner;

// 最多跑 count 条指令。程序退出或观察点触发时会提前停下。
void cpu_exec(Runner *runner, uint64_t count);
void runner_quit(Runner *runner, const char *reason);
