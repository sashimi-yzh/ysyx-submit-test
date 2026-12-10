// 指令缓存的标签和数据阵列，负责命中判断与回填写入。
module ysyx_25080230_icache_array
  import icache_pkg::*;
#(
  parameter int unsigned AddrWidth = ICacheAddrWidth,
  parameter int unsigned DataWidth = ICacheDataWidth,
  parameter int unsigned BlockBytes = ICacheBlockBytes,
  parameter int unsigned SetCount = ICacheSetCount,
  parameter int unsigned WayCount = ICacheWayCount,
  parameter icache_replacement_policy_e ReplacementPolicy = ICacheReplacementPolicy,
  localparam int unsigned LookupValueW = (AddrWidth > DataWidth) ? AddrWidth : DataWidth,
  localparam int unsigned BlockOffsetW = $clog2(BlockBytes),
  localparam int unsigned SetIndexBits = $clog2(SetCount),
  localparam int unsigned SetIndexW = (SetCount > 1) ? SetIndexBits : 1,
  localparam int unsigned TagW = AddrWidth - BlockOffsetW - SetIndexBits,
  localparam int unsigned WordCount = BlockBytes / (DataWidth / 8),
  localparam int unsigned WordIndexW = (WordCount > 1) ? $clog2(WordCount) : 1,
  localparam int unsigned WayIndexW = (WayCount > 1) ? $clog2(WayCount) : 1,
  localparam int unsigned DataDepth = SetCount * WordCount,
  localparam int unsigned DataAddrW = (DataDepth > 1) ? $clog2(DataDepth) : 1
) (

  input logic clk_i,
  input logic rst_ni,
  input logic flush_i,
  input logic invalidate_apply_i,

  core_bus_if.req_slave core_bus,
  icache_lookup_if.producer lookup,
  icache_refill_if.slave refill
);

  typedef logic [SetIndexW-1:0] set_index_t;
  typedef logic [WordIndexW-1:0] word_index_t;
  typedef logic [WayIndexW-1:0] way_index_t;
  typedef logic [TagW-1:0] tag_t;
  typedef logic [DataAddrW-1:0] data_addr_t;

  typedef struct packed {
    logic [LookupValueW-1:0] value;
    logic hit;
  } lookup_payload_t;

  logic valid_q[WayCount][SetCount];
  tag_t tag_rdata[WayCount];
  logic [DataWidth-1:0] data_rdata[WayCount];

  set_index_t lookup_set;
  tag_t lookup_tag;
  word_index_t lookup_word;
  logic [WayCount-1:0] lookup_hit_oh;
  logic lookup_hit;
  logic [DataWidth-1:0] lookup_rdata;
  lookup_payload_t lookup_push_payload;
  logic lookup_stream_ready;
  logic lookup_push;
  logic refill_line_conflict;
  logic lookup_refill_line;
  logic lookup_refill_hit;

  set_index_t refill_set;
  tag_t refill_tag;
  word_index_t refill_addr_word;
  logic [WayCount-1:0] refill_select_valid;
  way_index_t refill_victim_combo;
  way_index_t refill_way_q;
  logic refill_way_locked_q;
  logic refill_start;
  logic refill_done;
  logic [WordCount-1:0] refill_word_valid_q;

  function automatic set_index_t set_from_addr(input logic [AddrWidth-1:0] address);
    return (SetCount == 1) ? '0 : set_index_t'(address >> BlockOffsetW);
  endfunction

  function automatic word_index_t word_from_addr(input logic [AddrWidth-1:0] address);
    return (WordCount == 1) ? '0 : word_index_t'(address >> $clog2(DataWidth / 8));
  endfunction

  function automatic tag_t tag_from_addr(input logic [AddrWidth-1:0] address);
    return tag_t'(address >> (BlockOffsetW + SetIndexBits));
  endfunction

  // 每一路的数据存储按组连续排列，组号乘每行字数后加上行内字索引。
  function automatic data_addr_t data_addr_from(input set_index_t set, input word_index_t word);
    return data_addr_t'(set) * DataAddrW'(WordCount) + data_addr_t'(word);
  endfunction

  assign lookup_set = set_from_addr(core_bus.req_payload.addr);
  assign lookup_tag = tag_from_addr(core_bus.req_payload.addr);
  assign lookup_word = word_from_addr(core_bus.req_payload.addr);

  always_comb begin
    lookup_rdata = '0;
    for (int unsigned way = 0; way < WayCount; way++) begin
      // 各路并行比较标签，再用独热命中向量选通读数据。
      lookup_hit_oh[way] = core_bus.req_valid &&
          ((valid_q[way][lookup_set] && (tag_rdata[way] == lookup_tag)) ||
           (lookup_refill_hit && (refill_way_q == way_index_t'(way))));
      lookup_rdata |= {DataWidth{lookup_hit_oh[way]}} & data_rdata[way];
    end
  end

  assign lookup_hit = |lookup_hit_oh;

  // 查找载荷复用同一字段，命中携带指令字，缺失携带原请求地址。
  assign lookup_push_payload.value = LookupValueW'(lookup_rdata) |
      ({LookupValueW{!lookup_hit}} & LookupValueW'(core_bus.req_payload.addr));
  assign lookup_push_payload.hit = lookup_hit;

  // 已回填的字可提前命中，尚未到达的字需要等待。
  assign lookup_refill_line = refill.valid &&
      ((core_bus.req_payload.addr >> BlockOffsetW) == (refill.addr >> BlockOffsetW));
  assign lookup_refill_hit = lookup_refill_line && refill_way_locked_q &&
      refill_word_valid_q[lookup_word];
  assign refill_line_conflict = lookup_refill_line && !lookup_refill_hit;
  assign core_bus.req_ready = lookup_stream_ready && !refill_line_conflict;
  assign lookup_push = core_bus.req_valid && core_bus.req_ready;

  ysyx_25080230_stream_register #(
    // 允许旧查找项被冲刷的同时记录新输入。
    .AcceptInputOnFlush(1'b1),
    .T(lookup_payload_t)
) u_lookup_stream (
    .clk_i,
    .rst_ni,
    .flush_i,
    .valid_i(core_bus.req_valid && !refill_line_conflict),
    .ready_o(lookup_stream_ready),
    .data_i(lookup_push_payload),
    .valid_o(lookup.valid),
    .ready_i(lookup.ready),
    .data_o(lookup.payload)
);

  assign refill_set = set_from_addr(refill.addr);
  assign refill_tag = tag_from_addr(refill.addr);
  assign refill_addr_word = word_from_addr(refill.addr);
  // 回填起始拍选择替换路，后续各拍沿用该路。
  assign refill_start = refill.valid && !refill_way_locked_q;
  assign refill_done = refill.beat_valid && refill.payload.last;

  always_comb begin
    for (int unsigned way = 0; way < WayCount; way++)
      refill_select_valid[way] = valid_q[way][refill_set];
  end

  ysyx_25080230_icache_replacement_policy #(
    .SetCount(SetCount),
    .WayCount(WayCount),
    .ReplacementPolicy(ReplacementPolicy)
) u_replacement_policy (
    .clk_i,
    .rst_ni,
    .select_set_i(refill_set),
    .select_valid_i(refill_select_valid),
    .select_en_i(refill_start),
    .victim_way_o(refill_victim_combo),
    .hit_valid_i(lookup_push && lookup_hit),
    .hit_set_i(lookup_set),
    .hit_oh_i(lookup_hit_oh)
);

  for (genvar way = 0; way < WayCount; way++) begin : gen_way_mem
    logic tag_we;
    logic data_we;

    assign tag_we = refill_start && (refill_victim_combo == way_index_t'(way));
    assign data_we = refill.beat_valid && (refill_way_q == way_index_t'(way));

    ysyx_25080230_mem_1r1w #(
      .Width(TagW),
      .Depth(SetCount),
      .CombRead(1'b1)
) u_tag (
      .clk_i,
      .ren_i(1'b1),
      .raddr_i(lookup_set),
      .rdata_o(tag_rdata[way]),
      .wen_i(tag_we),
      .waddr_i(refill_set),
      .wdata_i(refill_tag)
);

    ysyx_25080230_mem_1r1w #(
      .Width(DataWidth),
      .Depth(DataDepth),
      .CombRead(1'b1)
) u_data (
      .clk_i,
      .ren_i(1'b1),
      .raddr_i(data_addr_from(lookup_set, lookup_word)),
      .rdata_o(data_rdata[way]),
      .wen_i(data_we),
      .waddr_i(data_addr_from(refill_set, refill_addr_word)),
      .wdata_i(refill.payload.data)
);
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      refill_way_locked_q <= 1'b0;
      refill_way_q <= '0;
    end else if (refill_start) begin
      refill_way_q <= refill_victim_combo;
      refill_way_locked_q <= 1'b1;
    end else if (refill_done) begin
      refill_way_locked_q <= 1'b0;
    end
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni || invalidate_apply_i || refill_start || refill_done ||
        (refill.beat_valid && refill.payload.error)) begin
      // 回填报错时清除部分到货的字标记，防止后续请求提前使用该行。
      refill_word_valid_q <= '0;
    end else if (refill.beat_valid) begin
      for (int unsigned word = 0; word < WordCount; word++)
        if (refill_addr_word == word[WordIndexW-1:0]) refill_word_valid_q[word] <= 1'b1;
    end
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni || invalidate_apply_i) begin
      for (int unsigned way = 0; way < WayCount; way++)
        for (int unsigned set = 0; set < SetCount; set++) valid_q[way][set] <= 1'b0;
    end else if (refill_start) begin
      valid_q[refill_victim_combo][refill_set] <= 1'b0;
    // 整行成功回填后才将其标记为有效。
    end else if (refill_done && !refill.payload.error) begin
      valid_q[refill_way_q][refill_set] <= 1'b1;
    end
  end

endmodule
