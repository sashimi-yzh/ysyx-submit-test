`timescale 1ns/1ps
`include "NPC_defines.v"

module tb;
  reg clock;
  reg reset;
  reg io_interrupt;

  axi_m2s_bundle_t cpu_m2s;
  axi_s2m_bundle_t cpu_s2m;

  reg        aw_pending;
  reg        w_pending;
  reg [31:0] awaddr_q;
  reg [31:0] wdata_q;
  reg  [3:0] wstrb_q;
  reg [8*16-1:0] serial_window;
  wire sim_halt;
  wire [31:0] sim_halt_code;

  assign sim_halt = dut.ysyx_25110284_sim_halt;
`ifdef ysyx_25110284_SPLIT_HALT_CODE
  // Yosys splitnets 可能在输出仿真网表前已拆分内部总线。
  `define HALT_BIT(n) dut.ysyx_25110284_sim_halt_code_``n``_
  assign sim_halt_code = {
    `HALT_BIT(31), `HALT_BIT(30), `HALT_BIT(29), `HALT_BIT(28),
    `HALT_BIT(27), `HALT_BIT(26), `HALT_BIT(25), `HALT_BIT(24),
    `HALT_BIT(23), `HALT_BIT(22), `HALT_BIT(21), `HALT_BIT(20),
    `HALT_BIT(19), `HALT_BIT(18), `HALT_BIT(17), `HALT_BIT(16),
    `HALT_BIT(15), `HALT_BIT(14), `HALT_BIT(13), `HALT_BIT(12),
    `HALT_BIT(11), `HALT_BIT(10), `HALT_BIT(9),  `HALT_BIT(8),
    `HALT_BIT(7),  `HALT_BIT(6),  `HALT_BIT(5),  `HALT_BIT(4),
    `HALT_BIT(3),  `HALT_BIT(2),  `HALT_BIT(1),  `HALT_BIT(0)
  };
  `undef HALT_BIT
`else
  assign sim_halt_code = dut.ysyx_25110284_sim_halt_code;
`endif

  ysyx_25110284 dut (
    .clock(clock),
    .reset(reset),
    .io_interrupt(io_interrupt),

    .io_master_awready(cpu_s2m.awready),
    .io_master_awvalid(cpu_m2s.awvalid),
    .io_master_awaddr(cpu_m2s.awaddr),
    .io_master_awid(cpu_m2s.awid),
    .io_master_awlen(cpu_m2s.awlen),
    .io_master_awsize(cpu_m2s.awsize),
    .io_master_awburst(cpu_m2s.awburst),
    .io_master_wready(cpu_s2m.wready),
    .io_master_wvalid(cpu_m2s.wvalid),
    .io_master_wdata(cpu_m2s.wdata),
    .io_master_wstrb(cpu_m2s.wstrb),
    .io_master_wlast(cpu_m2s.wlast),
    .io_master_bready(cpu_m2s.bready),
    .io_master_bvalid(cpu_s2m.bvalid),
    .io_master_bresp(cpu_s2m.bresp),
    .io_master_bid(cpu_s2m.bid),
    .io_master_arready(cpu_s2m.arready),
    .io_master_arvalid(cpu_m2s.arvalid),
    .io_master_araddr(cpu_m2s.araddr),
    .io_master_arid(cpu_m2s.arid),
    .io_master_arlen(cpu_m2s.arlen),
    .io_master_arsize(cpu_m2s.arsize),
    .io_master_arburst(cpu_m2s.arburst),
    .io_master_rready(cpu_m2s.rready),
    .io_master_rvalid(cpu_s2m.rvalid),
    .io_master_rresp(cpu_s2m.rresp),
    .io_master_rdata(cpu_s2m.rdata),
    .io_master_rlast(cpu_s2m.rlast),
    .io_master_rid(cpu_s2m.rid)
  );

  ysyx_25110284_Memory memory (
    .clk(clock),
    .rst(reset),
    .axi_m2s(cpu_m2s),
    .axi_s2m(cpu_s2m)
  );

  task automatic uart_emit;
    input [7:0] character;
    begin
      serial_window = {serial_window[8*16-9:0], character};
      if (serial_window[8*15-1:0] == "MicroBench PASS") begin
        $display("\n[netlist] MicroBench PASS detected");
        $finish;
      end
      if (serial_window[8*6-1:0] == "msh />") begin
        $display("\n[netlist] RT-Thread shell reached");
        $finish;
      end
    end
  endtask

  initial begin
    clock = 1'b0;
    reset = 1'b1;
    io_interrupt = 1'b0;
    aw_pending = 1'b0;
    w_pending = 1'b0;
    awaddr_q = 32'b0;
    wdata_q = 32'b0;
    wstrb_q = 4'b0;
    serial_window = 128'b0;

    repeat (20) @(posedge clock);
    reset = 1'b0;
  end

  always #0.5 clock = ~clock;

  wire aw_fire = cpu_m2s.awvalid && cpu_s2m.awready;
  wire w_fire  = cpu_m2s.wvalid  && cpu_s2m.wready;
  wire write_complete =
      (aw_pending || aw_fire) && (w_pending || w_fire);
  wire [31:0] write_addr =
      aw_fire ? cpu_m2s.awaddr : awaddr_q;
  wire [31:0] write_data =
      w_fire ? cpu_m2s.wdata : wdata_q;
  wire [3:0] write_strb =
      w_fire ? cpu_m2s.wstrb : wstrb_q;

  always @(posedge clock) begin
    if (reset) begin
      aw_pending <= 1'b0;
      w_pending <= 1'b0;
    end else begin
      if (sim_halt) begin
        if (sim_halt_code == 0) begin
          $display("\n[netlist] HIT GOOD TRAP");
          $finish;
        end else begin
          $fatal(1, "\n[netlist] HIT BAD TRAP code=%0d",
                 sim_halt_code);
        end
      end
      if (aw_fire) begin
        aw_pending <= 1'b1;
        awaddr_q <= cpu_m2s.awaddr;
      end
      if (w_fire) begin
        w_pending <= 1'b1;
        wdata_q <= cpu_m2s.wdata;
        wstrb_q <= cpu_m2s.wstrb;
      end
      if (write_complete) begin
        if ((write_addr & 32'hffff_fff8) == 32'h1000_0000 &&
            write_addr[7:0] == 8'h00) begin
          if (write_strb[0]) uart_emit(write_data[7:0]);
          if (write_strb[1]) uart_emit(write_data[15:8]);
          if (write_strb[2]) uart_emit(write_data[23:16]);
          if (write_strb[3]) uart_emit(write_data[31:24]);
        end
        aw_pending <= 1'b0;
        w_pending <= 1'b0;
      end
    end
  end

  initial begin
    #10_000_000;
    $fatal(1, "netlist simulation timeout");
  end
endmodule
