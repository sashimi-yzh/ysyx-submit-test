// 组相联 BTB 保存分支目标和 JAL 标记，每组独立轮转替换。
module ysyx_25080230_branch_target_table
  import riscv_core_pkg::*;
#(
  parameter int unsigned SetCount = BtbSetCount,
  parameter int unsigned WayCount = BtbWayCount
)(
  input logic clk_i,
  input logic rst_ni,
  input logic invalidate_i,
  input btb_tag_t predict_tag_i,
  output logic predict_hit_o,
  output btb_target_t predict_target_o,
  output logic predict_is_jal_o,
  input logic update_valid_i,
  input btb_tag_t update_tag_i,
  input btb_target_t update_target_i,
  input logic update_is_jal_i
);

  localparam int unsigned SetIndexWidth = (SetCount > 1) ? $clog2(SetCount) : 1;
  localparam int unsigned WayIndexWidth = (WayCount > 1) ? $clog2(WayCount) : 1;
  typedef logic [SetIndexWidth-1:0] set_index_t;
  typedef logic [WayIndexWidth-1:0] way_index_t;
  typedef struct packed {
    logic valid;
    btb_tag_t tag;
    btb_target_t target;
    logic is_jal;
  } entry_t;

  entry_t entries_q [SetCount][WayCount];
  set_index_t predict_set, update_set;
  way_index_t replacement_way, update_way;
  logic update_hit;

  // 从截短的 PC 标签低位提取组索引，命中仍需比较完整保存的标签。
  assign predict_set = set_index_t'(predict_tag_i & btb_tag_t'(SetCount - 1));
  assign update_set = set_index_t'(update_tag_i & btb_tag_t'(SetCount - 1));

  always_comb begin
    predict_hit_o = 1'b0;
    predict_target_o = '0;
    predict_is_jal_o = 1'b0;
    for (int unsigned way = 0; way < WayCount; way++) begin
      if (!invalidate_i && entries_q[predict_set][way].valid &&
          entries_q[predict_set][way].tag == predict_tag_i) begin
        predict_hit_o = 1'b1;
        predict_target_o |= entries_q[predict_set][way].target;
        predict_is_jal_o |= entries_q[predict_set][way].is_jal;
      end
    end
  end

  always_comb begin
    // 优先更新命中的旧表项，其次填入空路，最后使用轮转位置。
    logic empty_found;

    update_way = replacement_way;
    update_hit = 1'b0;
    empty_found = 1'b0;
    for (int unsigned way = 0; way < WayCount; way++) begin
      if (!update_hit && entries_q[update_set][way].valid &&
          entries_q[update_set][way].tag == update_tag_i) begin
        update_way = way_index_t'(way);
        update_hit = 1'b1;
      end else if (!update_hit && !empty_found && !entries_q[update_set][way].valid) begin

        update_way = way_index_t'(way);
        empty_found = 1'b1;
      end
    end
  end

  if (WayCount > 1) begin : gen_rr
    way_index_t next_way_q [SetCount];
    assign replacement_way = next_way_q[update_set];
    always_ff @(posedge clk_i) begin
      if (!rst_ni || invalidate_i) begin
        for (int unsigned set_idx = 0; set_idx < SetCount; set_idx++)
          next_way_q[set_idx] <= '0;
      // 只有分配新表项时推进轮转指针，更新原表项时保持指针。
      end else if (update_valid_i && !update_hit) begin
        next_way_q[update_set] <= update_way + 1'b1;
      end
    end
  end else begin : gen_single_way
    assign replacement_way = '0;
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni || invalidate_i) begin
      for (int unsigned set_idx = 0; set_idx < SetCount; set_idx++)
        for (int unsigned way = 0; way < WayCount; way++)
          entries_q[set_idx][way].valid <= 1'b0;
    end else if (update_valid_i) begin
      entries_q[update_set][update_way] <= '{
        valid: 1'b1, tag: update_tag_i, target: update_target_i, is_jal: update_is_jal_i
      };
    end
  end
endmodule
