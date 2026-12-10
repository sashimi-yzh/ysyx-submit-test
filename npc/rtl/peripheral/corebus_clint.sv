// CoreBus 本地计时器，提供 64 位 mtime 的两个 32 位只读窗口。
module ysyx_25080230_corebus_clint
  import riscv_bus_pkg::*;
#(
  parameter int unsigned AddrWidth = 32,
  parameter int unsigned DataWidth = 32,
  parameter logic [AddrWidth-1:0] MtimeAddr = 32'h0200_bff8
) (

  input logic clk_i,
  input logic rst_ni,

  core_bus_if.slave core_bus
);

  logic [63:0] mtime_q;
  logic rsp_valid_q;
  logic [DataWidth-1:0] rsp_rdata_q;
  logic rsp_error_q;
  logic mtime_addr_hit;
  logic word_read;
  logic unused_wdata;

  assign mtime_addr_hit = (core_bus.req_payload.addr == MtimeAddr) ||
      (core_bus.req_payload.addr == (MtimeAddr + AddrWidth'(4)));
  // 计时器只接受对齐的四字节读取，写入或未知偏移返回访问错误。
  assign word_read = !core_bus.req_payload.write &&
      (core_bus.req_payload.size == CORE_BUS_SIZE_WORD) &&
      (core_bus.req_payload.addr[1:0] == 2'b00);
  assign unused_wdata = ^core_bus.req_payload.wdata;

  assign core_bus.req_ready = !rsp_valid_q;
  assign core_bus.rsp_payload.rdata = rsp_rdata_q;
  assign core_bus.rsp_payload.error = rsp_error_q;
  assign core_bus.rsp_valid = rsp_valid_q;

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      mtime_q <= 64'b0;
      rsp_valid_q <= 1'b0;
      rsp_rdata_q <= '0;
      rsp_error_q <= 1'b0;
    end else begin
      // 计时器每个非复位周期递增，与当前是否有请求无关。
      mtime_q <= mtime_q + 64'd1;

      if (core_bus.rsp_fire) rsp_valid_q <= 1'b0;

      if (core_bus.req_fire) begin
        rsp_valid_q <= 1'b1;
        rsp_error_q <= !word_read || !mtime_addr_hit;
        if (word_read && mtime_addr_hit)
          rsp_rdata_q <= (core_bus.req_payload.addr == MtimeAddr) ? mtime_q[31:0] : mtime_q[63:32];
        else rsp_rdata_q <= '0;
      end
    end
  end

endmodule
