// 指令缓存顶层，连接阵列查找、响应选择和 AXI 缺失回填。
module ysyx_25080230_icache
  import riscv_bus_pkg::*;
  import icache_pkg::*;
#(
  parameter int unsigned AddrWidth = ICacheAddrWidth,
  parameter int unsigned DataWidth = ICacheDataWidth,
  parameter int unsigned IdWidth = 4,
  parameter int unsigned AxiId = ICACHE_AXI_ID,
  parameter int unsigned BlockBytes = ICacheBlockBytes,
  parameter int unsigned SetCount = ICacheSetCount,
  parameter int unsigned WayCount = ICacheWayCount,
  parameter icache_replacement_policy_e ReplacementPolicy = ICacheReplacementPolicy
) (

  input logic clk_i,
  input logic rst_ni,

  input logic flush_i,
  input logic invalidate_i,

  input logic miss_allowed_i,

  core_bus_if core_bus,
  axi4_if.master axi
`ifndef SYNTHESIS
  ,

  output icache_pkg::icache_performance_payload_t performance_o
`endif
);

  icache_lookup_if #(
    .AddrWidth(AddrWidth),
    .DataWidth(DataWidth)
) lookup ();
  icache_miss_if #(
    .AddrWidth(AddrWidth),
    .DataWidth(DataWidth)
) miss ();
  icache_refill_if #(
    .AddrWidth(AddrWidth),
    .DataWidth(DataWidth)
) refill ();

  typedef enum logic {
    InvalidateIdle,
    InvalidateDrain
  } invalidate_state_e;
  invalidate_state_e invalidate_state_q;
  logic lookup_pending;
  logic refill_active;
  logic invalidate_block;
  logic invalidate_apply;
  logic lookup_block;
  logic request_block;
  core_bus_if #(
    .AddrWidth(AddrWidth),
    .DataWidth(DataWidth)
) array_req ();

  assign lookup_pending = lookup.valid;
  assign refill_active = refill.valid;
  // 失效期间停止接收新请求，等查找和回填排空后再清除有效位。
  assign invalidate_block = invalidate_i || (invalidate_state_q == InvalidateDrain);
  assign invalidate_apply = (invalidate_state_q == InvalidateDrain) &&
      !lookup_pending && !refill_active;
  // 若冲刷已丢弃查找项而旧缺失响应仍在途，暂缓新请求以免响应错配。
  assign request_block = invalidate_block || lookup_block;
  assign array_req.req_valid = core_bus.req_valid && !request_block;
  assign array_req.req_payload = core_bus.req_payload;
  assign core_bus.req_ready = array_req.req_ready && !request_block;

  always_ff @(posedge clk_i) begin
    if (!rst_ni) invalidate_state_q <= InvalidateIdle;
    else if (invalidate_i) invalidate_state_q <= InvalidateDrain;
    else if (invalidate_apply) invalidate_state_q <= InvalidateIdle;
  end

  ysyx_25080230_icache_array #(
    .AddrWidth(AddrWidth),
    .DataWidth(DataWidth),
    .BlockBytes(BlockBytes),
    .SetCount(SetCount),
    .WayCount(WayCount),
    .ReplacementPolicy(ReplacementPolicy)
) u_array (
    .clk_i,
    .rst_ni,
    .flush_i,
    // 流水冲刷清理查找通道，排空后的失效信号再清标签有效位。
    .invalidate_apply_i(invalidate_apply),
    .core_bus(array_req),
    .lookup,
    .refill
);

  ysyx_25080230_icache_rsp #(
    .AddrWidth(AddrWidth),
    .DataWidth(DataWidth)
) u_rsp (
    .clk_i,
    .rst_ni,
    .miss_allowed_i,
    .lookup_block_o(lookup_block),
    .lookup,
    .miss,
    .core_bus
);

  ysyx_25080230_icache_miss #(
    .AddrWidth(AddrWidth),
    .DataWidth(DataWidth),
    .IdWidth(IdWidth),
    .AxiId(AxiId),
    .BlockBytes(BlockBytes)
) u_miss (
    .clk_i,
    .rst_ni,
    .miss,
    .refill,
    .axi
);

`ifndef SYNTHESIS
  icache_debug_if debug_bus ();
  assign debug_bus.bus = '{
    req_valid: core_bus.req_valid, req_ready: core_bus.req_ready,
    rsp_valid: core_bus.rsp_valid, rsp_ready: core_bus.rsp_ready
  };
  assign debug_bus.lookup_valid = lookup.valid;
  assign debug_bus.lookup_fire = lookup.fire;
  assign debug_bus.lookup_hit = lookup.payload.hit;

  ysyx_25080230_icache_performance_stats u_performance_stats (
    .clk_i,
    .rst_ni,
    .debug(debug_bus),
    .performance_o
);
`endif

endmodule
