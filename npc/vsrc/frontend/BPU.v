`include "NPC_defines.v"

// 静态预测：后向条件分支和 JAL 预测跳转，JALR、MRET 由 EX 重定向。
module ysyx_25110284_BPU (
  input  [31:0] pc,
  input  inst_decode_bundle_t idu_bundle,
  output        pred_taken,
  output [31:0] pred_next_pc
);

  wire [5:0] op = idu_bundle.op;
  wire is_branch =
      op == `ysyx_25110284_OP_BEQ  || op == `ysyx_25110284_OP_BNE  ||
      op == `ysyx_25110284_OP_BLT  || op == `ysyx_25110284_OP_BGE  ||
      op == `ysyx_25110284_OP_BLTU || op == `ysyx_25110284_OP_BGEU;

  // 复用 ID 已经符号扩展的立即数，顺序取指和预测跳转共用加法器。
  assign pred_taken = (op == `ysyx_25110284_OP_JAL) ||
                      (is_branch && idu_bundle.imm[31]);
  assign pred_next_pc = pc + (pred_taken ? idu_bundle.imm : 32'd4);

endmodule
