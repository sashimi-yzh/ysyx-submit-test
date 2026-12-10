// 判断分支是否跳转，计算实际目标并检查预测是否命中。
module ysyx_25080230_branch_unit
  import riscv_core_pkg::*;
(
  input branch_op_e branch_op_i,
  input word_t alu_target_i,
  input word_t rs1_value_i,
  input word_t rs2_value_i,
  input pc_t predicted_target_i,

  output logic taken_o,
  output pc_t target_pc_o,
  output logic target_match_o
);

  logic equal, unsigned_less, signed_less;

  assign equal = rs1_value_i == rs2_value_i;
  assign unsigned_less = rs1_value_i < rs2_value_i;
  assign signed_less = (rs1_value_i[XLen-1] != rs2_value_i[XLen-1]) ?
      rs1_value_i[XLen-1] : unsigned_less;

  always_comb begin
    taken_o = 1'b0;
    case (branch_op_i)
      BR_JAL, BR_JALR: taken_o = 1'b1;
      BR_BEQ: taken_o = equal;
      BR_BNE: taken_o = !equal;
      BR_BLT: taken_o = signed_less;
      BR_BGE: taken_o = !signed_less;
      BR_BLTU: taken_o = unsigned_less;
      BR_BGEU: taken_o = !unsigned_less;
      default:;
    endcase
  end

  // JALR 的目标最低位按指令语义清零。
  assign target_pc_o = (branch_op_i == BR_JALR) ? (alu_target_i & word_t'(~1)) : alu_target_i;

  // 本预测器未记录 JALR 间接目标，执行级始终重新确定其跳转地址。
  assign target_match_o = (branch_op_i != BR_JALR) &&
      (predicted_target_i == alu_target_i);

endmodule
