`timescale 1ns/1ps

module tb;
  reg clock;
  reg reset;
  reg io_interrupt;

  axi_m2s_bundle_t cpu_m2s;
  axi_s2m_bundle_t cpu_s2m;

  integer cycles;
  localparam integer MAX_CYCLES = 20_000_000;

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

  initial begin
    clock = 1'b0;
    reset = 1'b1;
    io_interrupt = 1'b0;
    cycles = 0;

    repeat (20) @(posedge clock);
    reset = 1'b0;
  end

  always #0.5 clock = ~clock;

  always @(posedge clock) begin
    if (!reset) begin
      cycles = cycles + 1;
      if (dut.inst_valid && dut.illegal_inst) begin
        $fatal(1, "FAIL: illegal instruction pc=%08x inst=%08x",
               dut.pc, dut.inst);
      end
      if (dut.inst_valid && (dut.inst == 32'h0010_0073)) begin
        if (dut.ebreak_code == 32'b0) begin
          $display("HIT GOOD TRAP at pc=%08x, cycles=%0d",
                   dut.pc, cycles);
          $finish;
        end else begin
          $fatal(1, "HIT BAD TRAP code=%0d at pc=%08x",
                 dut.ebreak_code, dut.pc);
        end
      end
      if (cycles >= MAX_CYCLES) begin
        $fatal(1, "FAIL: timeout after %0d cycles, pc=%08x",
               cycles, dut.pc);
      end
    end
  end
endmodule
