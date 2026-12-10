// 统计访存响应就绪延迟和请求、响应通道的反压周期。
`ifndef SYNTHESIS
module ysyx_25080230_memory_performance_stats
  import riscv_debug_pkg::*;
(
  input logic clk_i,
  input logic rst_ni,
  input logic flush_i,
  input logic [63:0] cycle_i,
  input riscv_bus_pkg::bus_debug_payload_t bus_i,
  output memory_performance_payload_t stats_o
);
  memory_performance_payload_t stats_q;
  logic waiting_q;
  logic response_seen_q;
  logic [63:0] request_cycle_q;
  logic sample_response;
  logic zero_cycle_response;
  logic req_fire, rsp_fire;

  assign req_fire = bus_i.req_valid && bus_i.req_ready;
  assign rsp_fire = bus_i.rsp_valid && bus_i.rsp_ready;

  assign zero_cycle_response = !waiting_q && req_fire && bus_i.rsp_valid;
  // 延迟截至 rsp_valid 首次出现，等待下游接收的时间由反压计数单独记录。
  assign sample_response = bus_i.rsp_valid && !flush_i &&
      (waiting_q ? !response_seen_q : req_fire);
  assign stats_o = stats_q;

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      stats_q <= '0;
      waiting_q <= 1'b0;
      response_seen_q <= 1'b0;
      request_cycle_q <= '0;
    end else begin
      if (sample_response) begin
        stats_q.response_count <= stats_q.response_count + 64'd1;
        stats_q.latency_cycle_sum <= stats_q.latency_cycle_sum +
            (waiting_q ? cycle_i - request_cycle_q : 64'd0);
      end

      // 分别累加上下游的等待周期，两类等待可以同拍出现。
      if (bus_i.req_valid && !bus_i.req_ready)
        stats_q.request_stall_cycle_count <= stats_q.request_stall_cycle_count + 64'd1;
      if (bus_i.rsp_valid && !bus_i.rsp_ready)
        stats_q.response_stall_cycle_count <= stats_q.response_stall_cycle_count + 64'd1;

      // 新握手优先更新计时起点，即使旧响应同拍离开也能开始记录下一笔。
      if (req_fire) begin
        request_cycle_q <= cycle_i;
        waiting_q <= !zero_cycle_response || !bus_i.rsp_ready;
        response_seen_q <= zero_cycle_response && !flush_i && !bus_i.rsp_ready;
      end else if (rsp_fire || flush_i) begin
        // 取指冲刷会清除旧事务的计时状态，后续请求重新计时。
        waiting_q <= 1'b0;
        response_seen_q <= 1'b0;
      end else if (sample_response) begin
        response_seen_q <= 1'b1;
      end
    end
  end

endmodule
`endif
