`include "NPC_defines.v"

module ysyx_25110284_IFU (
  input clk, input rst,

  //重定向
  input redirect_valid,
  input [31:0] redirect_target,

  //fence.i冲刷
  input fence_icache_flush,

  //流水线控制信号
  input  id_to_if_stall,
  input  [31:0] pred_next_pc,
  output reg if_to_id_valid,
  output if_to_id_bundle_t if_to_id_bits,

  //总线接口
  output axi_m2s_bundle_t axi_m2s,
  input  axi_s2m_bundle_t axi_s2m

  //仿真观察
`ifndef YOSYS
  ,
  output [31:0] PCTrace_fetch_pc,
  output reg [3:0] PCTrace_status

`ifdef ysyx_25110284_RTL_STATISTICS
  ,
  output [1:0] STA_ifu_cache_result,
  output       STA_ifu_miss_wait
`endif
`endif
);

`ifndef YOSYS
  reg [63:0] sim_cycle;
  wire PCTrace_cache_lookup_phase;
  wire PCTrace_cache_hit_resp_phase;
  wire PCTrace_cache_fill_resp_phase;
  wire PCTrace_cache_bypass_resp_phase;
`endif

  //cache请求和响应
  wire cache_resp_valid;
  wire [31:0] cache_resp_inst;
  wire cache_resp_error;

  // 控制字段与 payload 分开保存，避免 payload 被推断成带复位触发器。
  reg [31:0] if_to_id_pc;
  reg [31:0] if_to_id_inst;
  reg        if_to_id_exception_valid;
  reg  [3:0] if_to_id_exception_cause;
`ifndef YOSYS
  reg [63:0] if_to_id_fetch_cycle;
`endif

  assign if_to_id_bits.pc = if_to_id_pc;
  assign if_to_id_bits.inst = if_to_id_inst;
  assign if_to_id_bits.exception.valid = if_to_id_exception_valid;
  assign if_to_id_bits.exception.cause = if_to_id_exception_cause;
`ifndef YOSYS
  assign if_to_id_bits.fetch_cycle = if_to_id_fetch_cycle;
`endif

  //IF/ID可接收下游消费；当前指令可流向ID
  wire if_to_id_free = !if_to_id_valid || !id_to_if_stall;
  wire if_can_issue = if_to_id_valid && !redirect_valid;
  wire if_to_id_fire = if_to_id_free && if_can_issue;


  // IF/ID 有效时请求预测的下一条指令，否则继续请求已保存的 PC。
  wire cache_req_valid = if_to_id_free && !redirect_valid;
  wire [31:0] cache_req_addr = if_to_id_valid ? pred_next_pc : if_to_id_pc;

  //ICache响应写入IF
  //IF能接收
  wire cache_to_if_free = if_to_id_free && !redirect_valid;
  //ICache能发送
  wire cache_can_issue = cache_resp_valid && !redirect_valid;
  //IF接收ICache数据
  wire cache_to_if_fire = cache_to_if_free && cache_can_issue;


  // 控制状态：valid 和当前取指 PC 需要复位。
  always @(posedge clk or posedge rst) begin
    if (rst) begin
      if_to_id_valid <= 1'b0;
      if_to_id_pc <= `ysyx_25110284_PC_START;
`ifndef YOSYS
      sim_cycle <= 64'b0;
`endif
    end else if (redirect_valid) begin
      if_to_id_pc <= redirect_target;
      if_to_id_valid <= 1'b0;
`ifndef YOSYS
      sim_cycle <= sim_cycle + 64'd1;
`endif
    end else begin
`ifndef YOSYS
      sim_cycle <= sim_cycle + 64'd1;
`endif
      if (cache_to_if_fire) begin
        if_to_id_pc <= cache_req_addr;
        if_to_id_valid <= 1'b1;
      end else if (if_to_id_fire) begin
        // 未命中时也要保存本次请求地址，直到 ICache 返回或 EX 纠错。
        if_to_id_pc <= cache_req_addr;
        if_to_id_valid <= 1'b0;
      end
    end
  end

  // IF/ID payload 不复位：只有 if_to_id_valid=1 时 ID 才会消费。
  always @(posedge clk) begin
    if (redirect_valid) begin
      if_to_id_exception_valid <= 1'b0;
      if_to_id_exception_cause <= 4'b0;
`ifndef YOSYS
      if_to_id_fetch_cycle <= sim_cycle + 64'd1;
`endif
    end else if (cache_to_if_fire) begin
      if_to_id_inst <= cache_resp_inst;
      // cause 0：指令地址非对齐；cause 1：指令访问错误。
      if (cache_req_addr[1:0] != 2'b00) begin
        if_to_id_exception_valid <= 1'b1;
        if_to_id_exception_cause <= 4'd0;
      end else if (cache_resp_error) begin
        if_to_id_exception_valid <= 1'b1;
        if_to_id_exception_cause <= 4'd1;
      end else begin
        if_to_id_exception_valid <= 1'b0;
        if_to_id_exception_cause <= 4'b0;
      end
`ifndef YOSYS
      if_to_id_fetch_cycle <= sim_cycle + 64'd1;
`endif
    end else if (if_to_id_fire) begin
`ifndef YOSYS
      if_to_id_fetch_cycle <= sim_cycle + 64'd1;
`endif
    end
  end

  // 例化 ICache
  ysyx_25110284_ICache cache (
    .clk(clk),
    .rst(rst),
    .fence_icache_flush(fence_icache_flush),
    .flush(redirect_valid),
    .req_valid(cache_req_valid),
    .req_addr(cache_req_addr),
    .resp_valid(cache_resp_valid),
    .resp_ready(cache_to_if_free),
    .resp_inst(cache_resp_inst),
    .resp_error(cache_resp_error),
    .axi_m2s(axi_m2s),
    .axi_s2m(axi_s2m)
`ifndef YOSYS
    ,
    .PCTrace_lookup_phase(PCTrace_cache_lookup_phase),
    .PCTrace_hit_resp_phase(PCTrace_cache_hit_resp_phase),
    .PCTrace_fill_resp_phase(PCTrace_cache_fill_resp_phase),
    .PCTrace_bypass_resp_phase(PCTrace_cache_bypass_resp_phase)
`ifdef ysyx_25110284_RTL_STATISTICS
    ,
    .STA_cache_result(STA_ifu_cache_result),
    .STA_miss_wait(STA_ifu_miss_wait)
`endif
`endif
  );

`ifndef YOSYS
  //仿真观察
  assign PCTrace_fetch_pc = if_to_id_pc;

  localparam [3:0] PCTRACE_FETCH       = 4'd0;
  localparam [3:0] PCTRACE_STALL       = 4'd1;
  localparam [3:0] PCTRACE_AR_WAIT     = 4'd2;
  localparam [3:0] PCTRACE_R_WAIT      = 4'd3;
  localparam [3:0] PCTRACE_AR_FIRE     = 4'd4;
  localparam [3:0] PCTRACE_LOOKUP      = 4'd5;
  localparam [3:0] PCTRACE_HIT_RESP    = 4'd6;
  localparam [3:0] PCTRACE_FILL_RESP   = 4'd7;
  localparam [3:0] PCTRACE_BYPASS_RESP = 4'd8;
  localparam [3:0] PCTRACE_OTHER       = 4'd9;

  always @(*) begin
    PCTrace_status = PCTRACE_OTHER;
    if (if_to_id_fire)
      PCTrace_status = PCTRACE_FETCH;
    else if (if_to_id_valid && id_to_if_stall)
      PCTrace_status = PCTRACE_STALL;
    else if (axi_m2s.arvalid && !axi_s2m.arready)
      PCTrace_status = PCTRACE_AR_WAIT;
    else if (axi_m2s.rready && !axi_s2m.rvalid)
      PCTrace_status = PCTRACE_R_WAIT;
    else if (axi_m2s.arvalid && axi_s2m.arready)
      PCTrace_status = PCTRACE_AR_FIRE;
    else if (PCTrace_cache_lookup_phase)
      PCTrace_status = PCTRACE_LOOKUP;
    else if (PCTrace_cache_hit_resp_phase)
      PCTrace_status = PCTRACE_HIT_RESP;
    else if (PCTrace_cache_fill_resp_phase)
      PCTrace_status = PCTRACE_FILL_RESP;
    else if (PCTrace_cache_bypass_resp_phase)
      PCTrace_status = PCTRACE_BYPASS_RESP;
  end
`endif

endmodule
