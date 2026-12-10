// 为缓存回填选择替换路，支持固定、轮转和树形伪 LRU。
module ysyx_25080230_icache_replacement_policy
  import icache_pkg::*;
#(
  parameter int unsigned SetCount = ICacheSetCount,
  parameter int unsigned WayCount = ICacheWayCount,
  parameter icache_replacement_policy_e ReplacementPolicy = ICacheReplacementPolicy,
  localparam int unsigned SetIndexW = (SetCount > 1) ? $clog2(SetCount) : 1,
  localparam int unsigned WayIndexW = (WayCount > 1) ? $clog2(WayCount) : 1
) (

  input logic clk_i,
  input logic rst_ni,

  input  logic [SetIndexW-1:0] select_set_i,
  input  logic [WayCount-1:0]  select_valid_i,
  input  logic                 select_en_i,
  output logic [WayIndexW-1:0] victim_way_o,

  input logic                 hit_valid_i,
  input logic [SetIndexW-1:0] hit_set_i,
  input logic [WayCount-1:0]  hit_oh_i
);

  logic [WayIndexW-1:0] full_victim;
  logic [WayCount-1:0] select_victim_oh;

  assign select_victim_oh = WayCount'(1) << victim_way_o;

  if (WayCount == 1 || ReplacementPolicy == ICACHE_REPLACEMENT_FIXED) begin : gen_fixed
    assign full_victim = '0;

    logic unused_policy_inputs;
    assign unused_policy_inputs =
        ^{clk_i, rst_ni, select_set_i, select_en_i, hit_valid_i, hit_set_i, hit_oh_i,
          select_victim_oh};
  end else if (ReplacementPolicy == ICACHE_REPLACEMENT_ROUND_ROBIN) begin : gen_round_robin

    logic [WayIndexW-1:0] next_way_q[SetCount];

    // 轮转替换每组维护一个下一路索引。
    assign full_victim = next_way_q[select_set_i];

    always_ff @(posedge clk_i) begin
      if (!rst_ni) begin
        for (int unsigned set = 0; set < SetCount; set++) next_way_q[set] <= '0;
      end else if (select_en_i) begin
        if (victim_way_o == WayIndexW'(WayCount - 1)) next_way_q[select_set_i] <= '0;
        else next_way_q[select_set_i] <= victim_way_o + WayIndexW'(1);
      end
    end

    logic unused_hit;
    assign unused_hit = ^{hit_valid_i, hit_set_i, hit_oh_i, select_victim_oh};
  end else begin : gen_tree_plru

    localparam int unsigned TreeBits = WayCount - 1;
    localparam int unsigned TreeLevels = $clog2(WayCount);

    logic [TreeBits-1:0] plru_q[SetCount];

    // 沿树中的方向位逐层走到叶节点，找到近似最久未用的一路。
    function automatic logic [WayIndexW-1:0] select_plru_way(
        input logic [TreeBits-1:0] tree);
      int unsigned node;
      logic [WayIndexW-1:0] way;
      logic direction;

      node = 0;
      way = '0;
      for (int unsigned level = 0; level < TreeLevels; level++) begin
        direction = tree[node];
        way = way << 1;
        way[0] = direction;
        node = (node * 2) + 1 + int'(direction);
      end
      return way;
    endfunction

    // 被访问路沿途的方向位转向另一侧。
    function automatic logic [TreeBits-1:0] update_plru_tree_oh(
        input logic [TreeBits-1:0] tree, input logic [WayCount-1:0] accessed_oh);
      int unsigned node;
      int unsigned lo;
      int unsigned hi;
      int unsigned mid;
      logic go_right;
      logic [TreeBits-1:0] updated_tree;
      logic [WayCount-1:0] right_mask;

      node = 0;
      lo = 0;
      hi = WayCount;
      updated_tree = tree;
      for (int unsigned level = 0; level < TreeLevels; level++) begin
        mid = (lo + hi) / 2;
        right_mask = '0;
        for (int unsigned way = 0; way < WayCount; way++) begin
          if ((way >= mid) && (way < hi)) right_mask[way] = 1'b1;
        end
        go_right = |(accessed_oh & right_mask);
        updated_tree[node] = !go_right;
        if (go_right) begin
          node = (node * 2) + 2;
          lo = mid;
        end else begin
          node = (node * 2) + 1;
          hi = mid;
        end
      end
      return updated_tree;
    endfunction

    assign full_victim = select_plru_way(plru_q[select_set_i]);

    always_ff @(posedge clk_i) begin
      if (!rst_ni) begin
        for (int unsigned set = 0; set < SetCount; set++) plru_q[set] <= '0;
      end else begin
        if (hit_valid_i)
          plru_q[hit_set_i] <= update_plru_tree_oh(plru_q[hit_set_i], hit_oh_i);
        if (select_en_i)
          plru_q[select_set_i] <= update_plru_tree_oh(plru_q[select_set_i], select_victim_oh);
      end
    end
  end

  always_comb begin
    logic invalid_found;

    victim_way_o = full_victim;
    invalid_found = 1'b0;
    for (int unsigned way = 0; way < WayCount; way++) begin
      // 有空路时先填空路，整组有效时才按策略替换。
      if (!invalid_found && !select_valid_i[way]) begin
        victim_way_o = WayIndexW'(way);
        invalid_found = 1'b1;
      end
    end
  end

endmodule
