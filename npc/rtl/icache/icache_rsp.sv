// 在缓存命中结果和缺失响应之间选择，向取指端返回数据。
module ysyx_25080230_icache_rsp
  import icache_pkg::*;
#(
  parameter int unsigned AddrWidth = ICacheAddrWidth,
  parameter int unsigned DataWidth = ICacheDataWidth
) (
  input logic clk_i,
  input logic rst_ni,
  input logic miss_allowed_i,
  output logic lookup_block_o,

  icache_lookup_if.consumer lookup,
  icache_miss_if.master miss,
  core_bus_if.rsp_source core_bus
);

  logic lookup_hit;

  logic miss_pending_q;

  // 只有缺失已获准并且当前没有在途缺失，才能发送回填请求。
  assign miss.req_valid = lookup.valid && !lookup.payload.hit && miss_allowed_i && !miss_pending_q;
  assign miss.req_payload.addr = lookup.payload.value[AddrWidth-1:0];

  assign lookup_block_o = miss_pending_q && !lookup.valid;
  assign lookup_hit = lookup.valid && lookup.payload.hit;
  assign core_bus.rsp_valid = lookup.valid &&
      (lookup.payload.hit || (miss_pending_q && miss.rsp_valid));
  assign core_bus.rsp_payload = '{
    rdata: lookup_hit ? lookup.payload.value[DataWidth-1:0] : miss.rsp_payload.rdata,
    error: lookup_hit ? 1'b0 : miss.rsp_payload.error
  };
  // 冲刷后查找项可能已消失，此时直接排空旧缺失响应。
  assign miss.rsp_ready = core_bus.rsp_ready || !lookup.valid;
  // 查找条目在对应的取指响应被接收后出队。
  assign lookup.ready = core_bus.rsp_fire;

  always_ff @(posedge clk_i) begin
    if (!rst_ni) miss_pending_q <= 1'b0;
    else if (miss.rsp_fire) miss_pending_q <= 1'b0;
    else if (miss.req_fire) miss_pending_q <= 1'b1;
  end

endmodule
