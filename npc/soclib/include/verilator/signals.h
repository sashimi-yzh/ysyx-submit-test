// 定义从 SoC RTL 采样的退休事件及流水线、总线和缓存性能快照。
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  uint32_t pc;
  uint32_t instr;
  uint64_t instid;
  bool gpr_we;
  uint8_t gpr_waddr;
  uint32_t gpr_wdata;
  uint8_t mem_op;
  // 采样层保留 RTL 编码，提交给 runner 时再转换为访问字节数。
  uint8_t mem_size;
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
// 命中和缺失的次数与就绪延迟分别累计，供报告独立求平均。
typedef struct {
  uint64_t request_count;
  uint64_t hit_count;
  uint64_t hit_response_count;
  uint64_t hit_latency_cycle_sum;
  uint64_t miss_response_count;
  uint64_t miss_latency_cycle_sum;
} CachePerformanceCounters;
typedef struct {
  uint64_t cycle_count;
  uint64_t instret_count;
  uint64_t redirect_count;
  uint64_t if_local_stall_cycle_count;
  ClassPerformanceCounters classes[PERF_CLASS_COUNT];
  MemoryPerformanceCounters imem;
  MemoryPerformanceCounters dmem;
  CachePerformanceCounters icache;
} PerformanceCounters;
