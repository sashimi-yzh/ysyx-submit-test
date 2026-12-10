// SoC CPU 顶层，整合处理器、指令缓存、CLINT 和外部 AXI。
module ysyx_25080230
  import riscv_bus_pkg::*;
  import riscv_core_pkg::*;
`ifndef SYNTHESIS
  import riscv_debug_pkg::*;
`endif
(

  input clock,

  input reset,
  input io_interrupt,

  input io_master_awready,
  output io_master_awvalid,
  output [31:0] io_master_awaddr,
  output [3:0] io_master_awid,
  output [7:0] io_master_awlen,
  output [2:0] io_master_awsize,
  output [1:0] io_master_awburst,
  input io_master_wready,
  output io_master_wvalid,
  output [31:0] io_master_wdata,
  output [3:0] io_master_wstrb,
  output io_master_wlast,
  output io_master_bready,
  input io_master_bvalid,
  input [1:0] io_master_bresp,
  input [3:0] io_master_bid,
  input io_master_arready,
  output io_master_arvalid,
  output [31:0] io_master_araddr,
  output [3:0] io_master_arid,
  output [7:0] io_master_arlen,
  output [2:0] io_master_arsize,
  output [1:0] io_master_arburst,
  output io_master_rready,
  input io_master_rvalid,
  input [1:0] io_master_rresp,
  input [31:0] io_master_rdata,
  input io_master_rlast,
  input [3:0] io_master_rid,

  output io_slave_awready,
  input io_slave_awvalid,
  input [31:0] io_slave_awaddr,
  input [3:0] io_slave_awid,
  input [7:0] io_slave_awlen,
  input [2:0] io_slave_awsize,
  input [1:0] io_slave_awburst,
  output io_slave_wready,
  input io_slave_wvalid,
  input [31:0] io_slave_wdata,
  input [3:0] io_slave_wstrb,
  input io_slave_wlast,
  input io_slave_bready,
  output io_slave_bvalid,
  output [1:0] io_slave_bresp,
  output [3:0] io_slave_bid,
  output io_slave_arready,
  input io_slave_arvalid,
  input [31:0] io_slave_araddr,
  input [3:0] io_slave_arid,
  input [7:0] io_slave_arlen,
  input [2:0] io_slave_arsize,
  input [1:0] io_slave_arburst,
  input io_slave_rready,
  output io_slave_rvalid,
  output [1:0] io_slave_rresp,
  output [31:0] io_slave_rdata,
  output io_slave_rlast,
  output [3:0] io_slave_rid
);

  core_bus_if imem_bus ();
  core_bus_if dmem_bus ();
  core_bus_if clint_bus ();
  core_bus_if axi_dmem_bus ();
  axi4_if if_axi ();
  axi4_if mem_axi ();
  axi4_if core_axi ();
  logic rst_ni;
  logic imem_invalidate;
  logic imem_flush;
  logic imem_miss_allowed;

  // 外部 SoC 的高有效复位转换为核心使用的低有效复位。
  assign rst_ni = ~reset;

  ysyx_25080230_riscv_core_impl u_core (
    .clk_i(clock),
    .rst_ni,
    // 完整 SoC 从 Flash 映射区的启动地址取第一条指令。
    .boot_pc_i(32'h3000_0000),
    .imem(imem_bus),
    .dmem(dmem_bus),
    .imem_flush_o(imem_flush),
    .imem_invalidate_o(imem_invalidate),
    .imem_miss_allowed_o(imem_miss_allowed)
`ifndef SYNTHESIS
    , .debug_retire_valid_o(gen_debug.retire_valid),
    .debug_retire_o(gen_debug.retire),
    .performance_o(gen_debug.performance)
`endif
);

  // CLINT 地址窗口由本地计时器响应，其余数据访问经 AXI 发出。
  ysyx_25080230_corebus_addr_router #(
    .DeviceBase(32'h0200_0000),
    .DeviceMask(32'hffff_0000)
) u_dmem_router (
    .clk_i(clock),
    .rst_ni,
    .master_bus(dmem_bus),
    .device_bus(clint_bus),
    .fallback_bus(axi_dmem_bus)
);

  ysyx_25080230_corebus_clint #(
    .MtimeAddr(32'h0200_bff8)
) u_clint (
    .clk_i(clock),
    .rst_ni,
    .core_bus(clint_bus)
);

  ysyx_25080230_icache u_icache (
    .clk_i(clock),
    .rst_ni,
    .flush_i(imem_flush),
    .invalidate_i(imem_invalidate),
    .miss_allowed_i(imem_miss_allowed),
    .core_bus(imem_bus),
    .axi(if_axi)
`ifndef SYNTHESIS
    ,
    .performance_o(gen_debug.icache_performance)
`endif
);

  ysyx_25080230_mem_axi4 u_mem_axi4 (
    .clk_i(clock),
    .rst_ni,
    .core_bus(axi_dmem_bus),
    .axi(mem_axi)
);

  // 指令缓存回填和普通数据访问在外部 AXI 主口汇合。
  ysyx_25080230_axi4_fixed_priority_arb u_axi4_fixed_priority_arb (
    .clk_i(clock),
    .rst_ni,
    .if_axi,
    .mem_axi,
    .core_axi
);

  assign io_master_awvalid = core_axi.awvalid;
  assign io_master_awaddr = core_axi.aw_payload.addr;
  assign io_master_awid = core_axi.aw_payload.id;
  assign io_master_awlen = core_axi.aw_payload.len;
  assign io_master_awsize = core_axi.aw_payload.size;
  assign io_master_awburst = core_axi.aw_payload.burst;
  assign io_master_wvalid = core_axi.wvalid;
  assign io_master_wdata = core_axi.w_payload.data;
  assign io_master_wstrb = core_axi.w_payload.strb;
  assign io_master_wlast = core_axi.w_payload.last;
  assign io_master_bready = core_axi.bready;
  assign io_master_arvalid = core_axi.arvalid;
  assign io_master_araddr = core_axi.ar_payload.addr;
  assign io_master_arid = core_axi.ar_payload.id;
  assign io_master_arlen = core_axi.ar_payload.len;
  assign io_master_arsize = core_axi.ar_payload.size;
  assign io_master_arburst = core_axi.ar_payload.burst;
  assign io_master_rready = core_axi.rready;

  assign core_axi.awready = io_master_awready;
  assign core_axi.wready = io_master_wready;
  assign core_axi.bvalid = io_master_bvalid;
  assign core_axi.b_payload.resp = io_master_bresp;
  assign core_axi.b_payload.id = io_master_bid;
  assign core_axi.arready = io_master_arready;
  assign core_axi.rvalid = io_master_rvalid;
  assign core_axi.r_payload.resp = io_master_rresp;
  assign core_axi.r_payload.data = io_master_rdata;
  assign core_axi.r_payload.last = io_master_rlast;
  assign core_axi.r_payload.id = io_master_rid;

  // 当前 CPU 顶层只发起 AXI 事务，外部从接口保持空闲。
  assign io_slave_awready = 1'b0;
  assign io_slave_wready = 1'b0;
  assign io_slave_bvalid = 1'b0;
  assign io_slave_bresp = 2'b00;
  assign io_slave_bid = 4'b0;
  assign io_slave_arready = 1'b0;
  assign io_slave_rvalid = 1'b0;
  assign io_slave_rresp = 2'b00;
  assign io_slave_rdata = 32'b0;
  assign io_slave_rlast = 1'b0;
  assign io_slave_rid = 4'b0;

  logic unused_inputs;
  assign unused_inputs =
      ^{io_interrupt, io_slave_awvalid, io_slave_awaddr, io_slave_awid, io_slave_awlen,
        io_slave_awsize, io_slave_awburst, io_slave_wvalid, io_slave_wdata, io_slave_wstrb,
        io_slave_wlast, io_slave_bready, io_slave_arvalid, io_slave_araddr, io_slave_arid,
        io_slave_arlen, io_slave_arsize, io_slave_arburst, io_slave_rready};

`ifndef SYNTHESIS
  generate
    begin : gen_debug
      logic retire_valid;
      retire_debug_payload_t retire;
      performance_debug_payload_t performance;
      icache_pkg::icache_performance_payload_t icache_performance;
    end
  endgenerate

  logic core_retire_valid  /* verilator public_flat_rd */;

  logic [31:0] debug_retire_pc  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_instr  /* verilator public_flat_rd */;
  logic [63:0] debug_retire_instid  /* verilator public_flat_rd */;
  logic debug_retire_redirect_valid  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_redirect_target  /* verilator public_flat_rd */;
  logic [1:0] debug_retire_mem_op  /* verilator public_flat_rd */;
  logic [1:0] debug_retire_mem_size  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_mem_addr  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_mem_data  /* verilator public_flat_rd */;
  logic debug_retire_gpr_we  /* verilator public_flat_rd */;
  logic [4:0] debug_retire_gpr_waddr  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_gpr_wdata  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_mstatus  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_mtvec  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_mepc  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_mcause  /* verilator public_flat_rd */;
  logic [31:0] debug_retire_mtval  /* verilator public_flat_rd */;
  logic debug_retire_trap_taken  /* verilator public_flat_rd */;
  logic [63:0] debug_perf_cycle_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_instret_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_redirect_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_if_local_stall_cycle_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_class_instret_count [PerfClassCount] /* verilator public_flat_rd */;
  logic [63:0] debug_perf_class_id_local_stall_cycle_count [PerfClassCount] /* verilator public_flat_rd */;
  logic [63:0] debug_perf_class_ex_local_stall_cycle_count [PerfClassCount] /* verilator public_flat_rd */;
  logic [63:0] debug_perf_class_mem_local_stall_cycle_count [PerfClassCount] /* verilator public_flat_rd */;
  logic [63:0] debug_perf_class_wb_local_stall_cycle_count [PerfClassCount] /* verilator public_flat_rd */;
  logic [63:0] debug_perf_imem_response_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_imem_latency_cycle_sum /* verilator public_flat_rd */;
  logic [63:0] debug_perf_imem_request_stall_cycle_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_imem_response_stall_cycle_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_dmem_response_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_dmem_latency_cycle_sum /* verilator public_flat_rd */;
  logic [63:0] debug_perf_dmem_request_stall_cycle_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_dmem_response_stall_cycle_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_icache_request_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_icache_hit_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_icache_hit_response_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_icache_hit_latency_cycle_sum /* verilator public_flat_rd */;
  logic [63:0] debug_perf_icache_miss_response_count /* verilator public_flat_rd */;
  logic [63:0] debug_perf_icache_miss_latency_cycle_sum /* verilator public_flat_rd */;
`endif

`ifndef SYNTHESIS
  assign debug_retire_pc = gen_debug.retire.meta.pc;
  assign debug_retire_instr = gen_debug.retire.meta.instr;
  assign debug_retire_instid = gen_debug.retire.meta.instid;
  assign debug_retire_redirect_valid = gen_debug.retire.redirect.valid;
  assign debug_retire_redirect_target = gen_debug.retire.redirect.target_pc;
  assign debug_retire_mem_op = gen_debug.retire.mem.mem_op;
  assign debug_retire_mem_size = gen_debug.retire.mem.mem_size;
  assign debug_retire_mem_addr = gen_debug.retire.mem.mem_addr;
  assign debug_retire_mem_data = gen_debug.retire.mem.mem_data;
  assign debug_retire_gpr_we = gen_debug.retire.gpr_we;
  assign debug_retire_gpr_waddr = gen_debug.retire.gpr_waddr;
  assign debug_retire_gpr_wdata = gen_debug.retire.gpr_wdata;
  assign debug_retire_mstatus = gen_debug.retire.csr.mstatus;
  assign debug_retire_mtvec = gen_debug.retire.csr.mtvec;
  assign debug_retire_mepc = gen_debug.retire.csr.mepc;
  assign debug_retire_mcause = gen_debug.retire.csr.mcause;
  assign debug_retire_mtval = gen_debug.retire.csr.mtval;
  assign debug_retire_trap_taken = gen_debug.retire.trap_taken;
  assign debug_perf_cycle_count = gen_debug.performance.cycle_count;
  assign debug_perf_instret_count = gen_debug.performance.instret_count;
  assign debug_perf_redirect_count = gen_debug.performance.redirect_count;
  assign debug_perf_if_local_stall_cycle_count = gen_debug.performance.if_local_stall_cycle_count;

  for (genvar i = 0; i < PerfClassCount; i++) begin : gen_perf_classes
    assign debug_perf_class_instret_count[i] = gen_debug.performance.classes[i].instret_count;
    assign debug_perf_class_id_local_stall_cycle_count[i] = gen_debug.performance.classes[i].id_local_stall_cycle_count;
    assign debug_perf_class_ex_local_stall_cycle_count[i] = gen_debug.performance.classes[i].ex_local_stall_cycle_count;
    assign debug_perf_class_mem_local_stall_cycle_count[i] = gen_debug.performance.classes[i].mem_local_stall_cycle_count;
    assign debug_perf_class_wb_local_stall_cycle_count[i] = gen_debug.performance.classes[i].wb_local_stall_cycle_count;
  end

  assign debug_perf_imem_response_count = gen_debug.performance.imem.response_count;
  assign debug_perf_imem_latency_cycle_sum = gen_debug.performance.imem.latency_cycle_sum;
  assign debug_perf_imem_request_stall_cycle_count = gen_debug.performance.imem.request_stall_cycle_count;
  assign debug_perf_imem_response_stall_cycle_count = gen_debug.performance.imem.response_stall_cycle_count;

  assign debug_perf_dmem_response_count = gen_debug.performance.dmem.response_count;
  assign debug_perf_dmem_latency_cycle_sum = gen_debug.performance.dmem.latency_cycle_sum;
  assign debug_perf_dmem_request_stall_cycle_count = gen_debug.performance.dmem.request_stall_cycle_count;
  assign debug_perf_dmem_response_stall_cycle_count = gen_debug.performance.dmem.response_stall_cycle_count;

  assign debug_perf_icache_request_count = gen_debug.icache_performance.request_count;
  assign debug_perf_icache_hit_count = gen_debug.icache_performance.hit_count;
  assign debug_perf_icache_hit_response_count = gen_debug.icache_performance.hit_response_count;
  assign debug_perf_icache_hit_latency_cycle_sum = gen_debug.icache_performance.hit_latency_cycle_sum;
  assign debug_perf_icache_miss_response_count = gen_debug.icache_performance.miss_response_count;
  assign debug_perf_icache_miss_latency_cycle_sum = gen_debug.icache_performance.miss_latency_cycle_sum;

  assign core_retire_valid = gen_debug.retire_valid;
`endif

endmodule
