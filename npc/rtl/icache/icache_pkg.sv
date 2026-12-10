// 定义指令缓存默认几何参数、替换策略和性能计数类型。
package icache_pkg;

  // 默认几何供 SoC 顶层使用，模块仍可通过参数覆盖。
  parameter int unsigned ICacheAddrWidth = 32;
  parameter int unsigned ICacheDataWidth = 32;
  parameter int unsigned ICacheBlockBytes = 16;
  parameter int unsigned ICacheSetCount = 2;
  parameter int unsigned ICacheWayCount = 1;

  typedef enum logic [1:0] {
    ICACHE_REPLACEMENT_FIXED,
    ICACHE_REPLACEMENT_ROUND_ROBIN,
    ICACHE_REPLACEMENT_TREE_PLRU
  } icache_replacement_policy_e;

  parameter icache_replacement_policy_e ICacheReplacementPolicy =
      ICACHE_REPLACEMENT_ROUND_ROBIN;

`ifndef SYNTHESIS
  typedef struct packed {
    logic [63:0] request_count;
    logic [63:0] hit_count;
    logic [63:0] hit_response_count;
    logic [63:0] hit_latency_cycle_sum;
    logic [63:0] miss_response_count;
    logic [63:0] miss_latency_cycle_sum;
  } icache_performance_payload_t;
`endif

endpackage
