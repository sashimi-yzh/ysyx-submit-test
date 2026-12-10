// AXI 仲裁器。数据访存优先占用读地址通道，写通道由数据端独占。
module ysyx_25080230_axi4_fixed_priority_arb
  import riscv_bus_pkg::*;
#(
  parameter int unsigned IdWidth = 4,
  parameter int unsigned ICacheAxiId = ICACHE_AXI_ID,
  parameter int unsigned MemAxiId = MEM_AXI_ID
) (

  input logic clk_i,
  input logic rst_ni,

  axi4_if.slave if_axi,
  axi4_if.slave mem_axi,
  axi4_if.master core_axi
);

  logic ar_locked_q;
  logic ar_owner_mem_q;
  logic select_mem;

  // 地址等待握手时锁定请求来源，保证 AR 载荷在反压期间稳定。
  assign select_mem = ar_locked_q ? ar_owner_mem_q : mem_axi.arvalid;

  assign core_axi.awvalid = mem_axi.awvalid;
  assign core_axi.aw_payload = mem_axi.aw_payload;
  assign core_axi.wvalid = mem_axi.wvalid;
  assign core_axi.w_payload = mem_axi.w_payload;
  assign core_axi.bready = mem_axi.bready;
  assign mem_axi.awready = core_axi.awready;
  assign mem_axi.wready = core_axi.wready;
  assign mem_axi.bvalid = core_axi.bvalid;
  assign mem_axi.b_payload = core_axi.b_payload;
  // 指令缓存只发起读事务，因此其三个写通道均不参与仲裁。
  assign if_axi.awready = 1'b0;
  assign if_axi.wready = 1'b0;
  assign if_axi.bvalid = 1'b0;
  assign if_axi.b_payload = '0;

  assign core_axi.arvalid = select_mem ? mem_axi.arvalid : if_axi.arvalid;
  assign core_axi.ar_payload = select_mem ? mem_axi.ar_payload : if_axi.ar_payload;
  assign mem_axi.arready = select_mem && core_axi.arready;
  assign if_axi.arready = !select_mem && core_axi.arready;

  // 根据返回 ID 将读数据和反压送回原请求端。
  always_comb begin
    core_axi.rready = 1'b0;
    if_axi.rvalid = 1'b0;
    if_axi.r_payload = '0;
    mem_axi.rvalid = 1'b0;
    mem_axi.r_payload = '0;

    if (core_axi.rvalid) begin
      unique case (core_axi.r_payload.id)
        IdWidth'(ICacheAxiId): begin
          if_axi.rvalid = 1'b1;
          if_axi.r_payload = core_axi.r_payload;
          core_axi.rready = if_axi.rready;
        end
        IdWidth'(MemAxiId): begin
          mem_axi.rvalid = 1'b1;
          mem_axi.r_payload = core_axi.r_payload;
          core_axi.rready = mem_axi.rready;
        end
        default:;
      endcase
    end
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      ar_locked_q <= 1'b0;
      ar_owner_mem_q <= 1'b0;
    // 地址实际握手后解除锁定，下一笔请求重新按固定优先级选源。
    end else if (ar_locked_q) begin
      if (core_axi.ar_fire) ar_locked_q <= 1'b0;
    end else if (core_axi.arvalid && !core_axi.arready) begin
      ar_locked_q <= 1'b1;
      ar_owner_mem_q <= select_mem;
    end
  end

endmodule
