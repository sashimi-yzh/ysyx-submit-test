// 联合 BTB 和 BHT。BTB 命中后，JAL 直接预测跳转，条件分支由 BHT 决定方向。
module ysyx_25080230_branch_predictor
  import riscv_core_pkg::*;
#(
  parameter int unsigned SetCount = BtbSetCount,
  parameter int unsigned WayCount = BtbWayCount,
  parameter int unsigned BhtEntries = BhtEntryCount
)(
  input logic clk_i,
  input logic rst_ni,

  input logic invalidate_i,
  branch_predict_if.responder predict,
  branch_update_if.consumer update
);

  logic btb_hit, btb_is_jal, branch_taken, update_branch;
  btb_target_t btb_target;

  // JAL 更新目标表，不消耗条件分支历史表的计数器。
  assign update_branch = update.valid && !update.payload.is_jal;

  ysyx_25080230_branch_target_table #(
    .SetCount(SetCount), .WayCount(WayCount)
) u_btb (
    .clk_i, .rst_ni, .invalidate_i,
    .predict_tag_i(predict.tag),
    .predict_hit_o(btb_hit),
    .predict_target_o(btb_target),
    .predict_is_jal_o(btb_is_jal),
    .update_valid_i(update.valid),
    .update_tag_i(update.payload.tag),
    .update_target_i(update.payload.target),
    .update_is_jal_i(update.payload.is_jal)
);

  ysyx_25080230_branch_bht #(.EntryCount(BhtEntries)) u_bht (
    .clk_i, .rst_ni, .invalidate_i,
    .predict_tag_i(predict.tag),
    .predict_taken_o(branch_taken),
    .update_valid_i(update_branch),
    .update_tag_i(update.payload.tag),
    .update_taken_i(update.payload.taken)
);

  always_comb begin
    predict.payload = '0;
    // 只有拿到可用目标时才发出跳转预测。
    if (btb_hit && (btb_is_jal || branch_taken))
      predict.payload = '{taken: 1'b1, target: btb_target};
  end
endmodule
