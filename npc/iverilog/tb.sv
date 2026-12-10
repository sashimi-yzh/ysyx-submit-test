// Icarus 测试台，连接 CPU 和 AXI 内存模型，提供复位、超时和可选波形输出。
`timescale 1ns / 1ps

module tb;
  reg clock = 0;
  reg reset = 1;
  // 每五个时间单位翻转时钟，形成完整的十单位周期。
  always #5 clock = ~clock;

  wire awready, awvalid, wready, wvalid, wlast, bready, bvalid;
  wire arready, arvalid, rready, rvalid, rlast;
  wire [31:0] awaddr, wdata, araddr, rdata;
  wire [3:0] awid, wstrb, bid, arid, rid;
  wire [7:0] awlen, arlen;
  wire [2:0] awsize, arsize;
  wire [1:0] awburst, bresp, arburst, rresp;

  ysyx_25080230 dut (
    .clock(clock), .reset(reset), .io_interrupt(1'b0),
    .io_master_awready(awready), .io_master_awvalid(awvalid),
    .io_master_awaddr(awaddr), .io_master_awid(awid),
    .io_master_awlen(awlen), .io_master_awsize(awsize), .io_master_awburst(awburst),
    .io_master_wready(wready), .io_master_wvalid(wvalid),
    .io_master_wdata(wdata), .io_master_wstrb(wstrb), .io_master_wlast(wlast),
    .io_master_bready(bready), .io_master_bvalid(bvalid),
    .io_master_bresp(bresp), .io_master_bid(bid),
    .io_master_arready(arready), .io_master_arvalid(arvalid),
    .io_master_araddr(araddr), .io_master_arid(arid),
    .io_master_arlen(arlen), .io_master_arsize(arsize), .io_master_arburst(arburst),
    .io_master_rready(rready), .io_master_rvalid(rvalid),
    .io_master_rresp(rresp), .io_master_rdata(rdata),
    .io_master_rlast(rlast), .io_master_rid(rid),

    .io_slave_awready(), .io_slave_awvalid(1'b0), .io_slave_awaddr(32'b0),
    .io_slave_awid(4'b0), .io_slave_awlen(8'b0),
    .io_slave_awsize(3'b0), .io_slave_awburst(2'b0),
    .io_slave_wready(), .io_slave_wvalid(1'b0), .io_slave_wdata(32'b0),
    .io_slave_wstrb(4'b0), .io_slave_wlast(1'b0),
    .io_slave_bready(1'b0), .io_slave_bvalid(), .io_slave_bresp(), .io_slave_bid(),
    .io_slave_arready(), .io_slave_arvalid(1'b0), .io_slave_araddr(32'b0),
    .io_slave_arid(4'b0), .io_slave_arlen(8'b0),
    .io_slave_arsize(3'b0), .io_slave_arburst(2'b0),
    .io_slave_rready(1'b0), .io_slave_rvalid(), .io_slave_rresp(),
    .io_slave_rdata(), .io_slave_rlast(), .io_slave_rid()
  );

  axi_memory memory (.*);

  integer max_cycles = 100000000;
  integer cycles = 0;
  string wave_path;
  initial begin
    if ($value$plusargs("max_cycles=%d", max_cycles)) begin end
    if ($value$plusargs("wave=%s", wave_path)) begin
      $dumpfile(wave_path);
      $dumpvars(0, tb);
    end
    @(posedge clock);
    repeat (10) @(posedge clock);
    reset <= 1'b0;
  end

  // 到达周期上限仍未检测到结束条件时，以超时退出。
  always @(posedge clock) begin
    if (!reset) begin
      cycles <= cycles + 1;
      if (cycles + 1 >= max_cycles) $fatal(1, "TIMEOUT after %0d cycles", max_cycles);
    end
  end
endmodule
