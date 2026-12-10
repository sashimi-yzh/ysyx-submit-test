// 分别累加指令缓存命中与缺失的响应次数和就绪延迟。
`ifndef SYNTHESIS
module ysyx_25080230_icache_performance_stats
  import icache_pkg::*;
(
  input logic clk_i,
  input logic rst_ni,
  icache_debug_if.consumer debug,
  output icache_performance_payload_t performance_o
);

  icache_performance_payload_t stats_q;
  logic request_accepted_q;
  logic response_seen_q;
  logic [63:0] request_cycle_q;
  logic [63:0] cycle_q;
  logic sample_response;
  logic request_fire;

  assign request_fire = debug.bus.req_valid && debug.bus.req_ready;

  // 同一响应即使被反压多拍，也只在首次有效时记一次。
  assign sample_response = debug.bus.rsp_valid && debug.lookup_valid && !response_seen_q;
  assign performance_o = stats_q;

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      stats_q <= '0;
      request_accepted_q <= 1'b0;
      response_seen_q <= 1'b0;
      request_cycle_q <= '0;
      cycle_q <= '0;
    end else begin

      // 请求握手后的下一拍读取查找命中结果，与刚接收的请求配对。
      if (request_accepted_q) begin
        stats_q.request_count <= stats_q.request_count + 64'd1;
        if (debug.lookup_hit)
          stats_q.hit_count <= stats_q.hit_count + 64'd1;
      end
      // 延迟取自请求握手到响应首次有效，命中和缺失分别累计。
      if (sample_response) begin
        if (debug.lookup_hit) begin
          stats_q.hit_response_count <= stats_q.hit_response_count + 64'd1;
          stats_q.hit_latency_cycle_sum <= stats_q.hit_latency_cycle_sum + (cycle_q - request_cycle_q);
        end else begin
          stats_q.miss_response_count <= stats_q.miss_response_count + 64'd1;
          stats_q.miss_latency_cycle_sum <= stats_q.miss_latency_cycle_sum + (cycle_q - request_cycle_q);
        end
      end

      cycle_q <= cycle_q + 64'd1;
      request_accepted_q <= request_fire;
      if (request_fire) begin
        request_cycle_q <= cycle_q;
        response_seen_q <= 1'b0;
      end else if (debug.lookup_fire) begin
        response_seen_q <= 1'b0;
      end else if (sample_response) begin
        response_seen_q <= 1'b1;
      end
    end
  end

endmodule
`endif
