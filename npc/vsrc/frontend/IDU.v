`include "NPC_defines.v"

module ysyx_25110284_IDU (
  input clk,
  input rst,

  //IF的输入
  input if_to_id_valid,
  input if_to_id_bundle_t if_to_id_bits,

  //给IF的输入
  output id_to_if_stall,
  output [31:0] pred_next_pc,

  //寄存器提供的操作数
  input  [31:0] rs1_data,
  input  [31:0] rs2_data,

  //流水线控制
  input id_hazard,
  input ex_to_id_stall,
  input redirect_valid,
  input exception_valid,

  //ID的输出
  output reg id_to_ex_valid,
  output var id_to_ex_bundle_t id_to_ex_bits,

  // 译码结果
  output inst_decode_bundle_t idu_bundle
);

  wire [31:0] inst = if_to_id_bits.inst;

  //译码模块
  ysyx_25110284_Decoder decoder (
    .inst(inst),
    .idu_bundle(idu_bundle)
  );

  wire pred_taken;
  ysyx_25110284_BPU bpu (
    .pc(if_to_id_bits.pc),
    .idu_bundle(idu_bundle),
    .pred_taken(pred_taken),
    .pred_next_pc(pred_next_pc)
  );

  //异常信息
  wire       id_exception_valid =
      idu_bundle.illegal_inst ||
      (idu_bundle.op == `ysyx_25110284_OP_EBREAK) ||
      (idu_bundle.op == `ysyx_25110284_OP_ECALL);
  wire [3:0] id_exception_cause =
      idu_bundle.illegal_inst              ? 4'd2 :
      (idu_bundle.op == `ysyx_25110284_OP_EBREAK)   ? 4'd3 :
      (idu_bundle.op == `ysyx_25110284_OP_ECALL)    ? 4'd11 :
                                             4'd0;

  //ID/EX 寄存器可以接收新指令
  wire id_to_ex_free = !id_to_ex_valid || !ex_to_id_stall;

  //当前指令本身具备进入 EX 的条件
  wire id_can_issue =
      if_to_id_valid && !id_hazard && !redirect_valid;
  wire id_to_ex_fire = id_to_ex_free && id_can_issue;


  //阻塞IF
  assign id_to_if_stall =
      !id_to_ex_free || id_hazard || redirect_valid;

  //ID/EX 流水寄存器
  always @(posedge clk or posedge rst) begin
    if (rst) begin
      id_to_ex_valid <= 1'b0;
    end else if (exception_valid) begin
      id_to_ex_valid <= 1'b0;
    end else if (id_to_ex_free) begin
      id_to_ex_valid <= id_can_issue;
    end
  end

  // payload 不复位：只有 id_to_ex_valid=1 时 EX 才会消费。
  always @(posedge clk) begin
    if (!exception_valid && id_to_ex_free && id_to_ex_fire) begin
      id_to_ex_bits.pc         <= if_to_id_bits.pc;
      id_to_ex_bits.inst       <= if_to_id_bits.inst;
      id_to_ex_bits.pred_taken <= pred_taken;
      id_to_ex_bits.idu_bundle <= idu_bundle;
      id_to_ex_bits.rd         <= inst[11:7];
      id_to_ex_bits.rs1        <= inst[19:15];
      id_to_ex_bits.rs2        <= inst[24:20];
      id_to_ex_bits.rs1_data   <= rs1_data;
      id_to_ex_bits.rs2_data   <= rs2_data;
      id_to_ex_bits.exception  <= if_to_id_bits.exception;
      if (!if_to_id_bits.exception.valid && id_exception_valid) begin
        id_to_ex_bits.exception.valid <= 1'b1;
        id_to_ex_bits.exception.cause <= id_exception_cause;
      end
`ifndef YOSYS
      id_to_ex_bits.fetch_cycle <= if_to_id_bits.fetch_cycle;
`endif
    end
  end

endmodule
