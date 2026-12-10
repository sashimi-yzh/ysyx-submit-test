// 分支历史表以二位饱和计数器记录条件分支方向。
module ysyx_25080230_branch_bht
  import riscv_core_pkg::*;
#(
  parameter int unsigned EntryCount = BhtEntryCount
)(
  input logic clk_i,
  input logic rst_ni,
  input logic invalidate_i,
  input btb_tag_t predict_tag_i,
  output logic predict_taken_o,
  input logic update_valid_i,
  input btb_tag_t update_tag_i,
  input logic update_taken_i
);

  localparam int unsigned IndexWidth = (EntryCount > 1) ? $clog2(EntryCount) : 1;
  typedef logic [IndexWidth-1:0] index_t;
  logic [1:0] counters_q [EntryCount];
  index_t predict_index, update_index;

  function automatic index_t index_from_tag(input btb_tag_t tag);
    index_t index;
    index = index_t'(tag);
    return (int'(index) < EntryCount) ? index : index_t'(int'(index) - EntryCount);
  endfunction

  assign predict_index = index_from_tag(predict_tag_i);
  assign update_index = index_from_tag(update_tag_i);
  // 计数器最高位作为方向判定，复位到弱不跳转。
  assign predict_taken_o = counters_q[predict_index][1];

  always_ff @(posedge clk_i) begin
    if (!rst_ni || invalidate_i) begin
      for (int unsigned idx = 0; idx < EntryCount; idx++) counters_q[idx] <= 2'b01;
    end else if (update_valid_i) begin
      // 实际跳转时递增，未跳时递减，达到端点后饱和。
      if (update_taken_i && counters_q[update_index] != 2'b11)
        counters_q[update_index] <= counters_q[update_index] + 2'b01;
      else if (!update_taken_i && counters_q[update_index] != 2'b00)
        counters_q[update_index] <= counters_q[update_index] - 2'b01;
    end
  end
endmodule
