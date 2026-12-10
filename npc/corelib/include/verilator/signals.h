// 定义从最小平台 RTL 读取的退休记录与性能快照。
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  uint32_t pc;
  uint32_t instr;
  uint64_t instid;

  bool gpr_we;
  uint32_t gpr_waddr;
  uint32_t gpr_wdata;

  uint8_t mem_op;
  // 保留 RTL 的访问宽度编码，由退休记录转换函数换算为字节数。
  uint32_t mem_size;
  uint32_t mem_addr;
  uint32_t mem_data;

  bool redirect_valid;
  uint32_t redirect_target;

  uint32_t mstatus;
  uint32_t mtvec;
  uint32_t mepc;
  uint32_t mcause;
  uint32_t mtval;
  bool trap_taken;
} RetireEvent;

enum { PERF_CLASS_COUNT = 7 };
typedef struct {
  uint64_t instret_count;
  uint64_t id_local_stall_cycle_count;
  uint64_t ex_local_stall_cycle_count;
  uint64_t mem_local_stall_cycle_count;
  uint64_t wb_local_stall_cycle_count;
} ClassPerformanceCounters;
typedef struct {
  uint64_t response_count;
  uint64_t latency_cycle_sum;
  uint64_t request_stall_cycle_count;
  uint64_t response_stall_cycle_count;
} MemoryPerformanceCounters;
typedef struct {
  uint64_t cycle_count;
  uint64_t instret_count;
  uint64_t redirect_count;
  uint64_t if_local_stall_cycle_count;
  ClassPerformanceCounters classes[PERF_CLASS_COUNT];
  MemoryPerformanceCounters imem;
  MemoryPerformanceCounters dmem;
} PerformanceCounters;
