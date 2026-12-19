`include "NPC_defines.v"

module ysyx_25110284_EXU (
  input clk,
  input rst,

  // ID/EX 输入
  input id_to_ex_valid,
  input id_to_ex_bundle_t id_to_ex_bits,

  //阻塞IDU
  output ex_to_id_stall,
  //转发给ID
  output [31:0] ex_forward_data,

  //LSU阻塞
  input ls_to_ex_stall,
  //WB提交异常后冲刷年轻指令
  input exception_valid,

  //输出给LSU
  output reg ex_to_ls_valid,
  output var ex_to_ls_bundle_t ex_to_ls_bits,

  // CSR 和异常入口
  input [31:0] CSR_rdata,
  input [31:0] mtvec_data,
  input [31:0] mepc_data,

  //控制流重定向
  output ex_redirect_valid,
  output [31:0] ex_redirect_target,

  //fence.i冲刷icache
  output fence_icache_flush
);

  //执行输入
  wire [31:0] pc = id_to_ex_bits.pc;
  wire inst_decode_bundle_t idu_bundle;
  assign idu_bundle = id_to_ex_bits.idu_bundle;
  wire [31:0] rs2_data = id_to_ex_bits.rs2_data;

  //ALU结果和指令自身的重定向候选
  wire [31:0] alu_result;
  wire [31:0] CSR_alu_result;
  wire        ex_jump_valid;
  wire [31:0] ex_jump_target;

  ysyx_25110284_ALU alu (
    .id_to_ex_bits(id_to_ex_bits),
    .CSR_rdata(CSR_rdata),
    .mepc_data(mepc_data),
    .alu_result(alu_result),
    .CSR_alu_result(CSR_alu_result),
    .ex_jump_valid(ex_jump_valid),
    .ex_jump_target(ex_jump_target)
  );

  // JAL/JALR 在 EX 生成返回地址，前递和下游写回复用同一份结果。
  // load/store 仍传递有效地址，load 的前递要等到 LS。
  wire [31:0] pc_plus4 = pc + 32'd4;
  assign ex_forward_data =
      (idu_bundle.op == `ysyx_25110284_OP_JAL ||
       idu_bundle.op == `ysyx_25110284_OP_JALR)
          ? pc_plus4
          : alu_result;

  // store 和 CSR 写入互斥，复用一个 EX/LS 字段。
  wire is_csr = idu_bundle.op == `ysyx_25110284_OP_CSRRW ||
                idu_bundle.op == `ysyx_25110284_OP_CSRRS;

  //EX/LS寄存器可以接收新指令
  wire ex_to_ls_free = !ex_to_ls_valid || !ls_to_ex_stall;
  //当前EX指令具备进入LS的条件
  wire ex_can_issue = id_to_ex_valid && !exception_valid;
  wire ex_to_ls_fire = ex_to_ls_free && ex_can_issue;

  //阻塞IDU
  assign ex_to_id_stall = !ex_to_ls_free;

  //fence.i冲刷icache
  assign fence_icache_flush =
      id_to_ex_valid &&
      (idu_bundle.op == `ysyx_25110284_OP_FENCE_I) &&
      ex_to_ls_free;

  // 只预测 PC 相对跳转，目标与 ALU 使用相同的 PC 和立即数，只需核对方向。
  // JALR 和 MRET 的 pred_taken 为 0，仍由 EX 给出目标。fence.i 强制重取。
  wire pred_miss = id_to_ex_bits.pred_taken != ex_jump_valid;
  assign ex_redirect_valid =
      id_to_ex_valid &&
      !id_to_ex_bits.exception.valid &&
      (pred_miss || fence_icache_flush);
  assign ex_redirect_target = ex_jump_valid ? ex_jump_target : pc_plus4;

  //仿真环境使用
  wire [31:0] next_pc =
      (id_to_ex_valid && (idu_bundle.op == `ysyx_25110284_OP_EBREAK)) ? pc :
      ex_redirect_target;

  //EX/LS 流水寄存器
  always @(posedge clk or posedge rst) begin
    if (rst) begin
      ex_to_ls_valid <= 1'b0;
    //发生异常 
    end else if (exception_valid) begin
      ex_to_ls_valid <= 1'b0;
    end else if (ex_to_ls_free) begin
      ex_to_ls_valid <= ex_can_issue;
    end
  end

  // payload 不复位：只有 ex_to_ls_valid=1 时 LSU 才会消费。
  always @(posedge clk) begin
    if (!exception_valid && ex_to_ls_free && ex_to_ls_fire) begin
      ex_to_ls_bits.pc             <= pc;
      ex_to_ls_bits.inst           <= id_to_ex_bits.inst;
      ex_to_ls_bits.idu_bundle     <= idu_bundle;
      ex_to_ls_bits.rd             <= id_to_ex_bits.rd;
      ex_to_ls_bits.result         <= ex_forward_data;
      ex_to_ls_bits.store_or_csr_data <= is_csr ? CSR_alu_result : rs2_data;
      ex_to_ls_bits.next_pc        <= next_pc;
      ex_to_ls_bits.exception      <= id_to_ex_bits.exception;
`ifndef YOSYS
      ex_to_ls_bits.fetch_cycle <= id_to_ex_bits.fetch_cycle;
`endif
    end
  end

endmodule
