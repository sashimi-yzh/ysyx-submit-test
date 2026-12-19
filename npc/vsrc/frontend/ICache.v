`include "NPC_defines.v"

module ysyx_25110284_ICache (
  input clk, input rst,

  input fence_icache_flush,
  input flush,

  input        req_valid,
  input [31:0] req_addr,

  output reg   resp_valid,
  input        resp_ready,
  output reg [31:0] resp_inst,
  output reg   resp_error,

  output axi_m2s_bundle_t axi_m2s,
  input  axi_s2m_bundle_t axi_s2m

`ifndef YOSYS
  ,
  output PCTrace_lookup_phase,
  output PCTrace_hit_resp_phase,
  output PCTrace_fill_resp_phase,
  output PCTrace_bypass_resp_phase
`ifdef ysyx_25110284_RTL_STATISTICS
  ,
  output [1:0] STA_cache_result,
  output       STA_miss_wait
`endif
`endif
);

  // 1. 缓存与状态寄存器
  // 两行直接映射，每行 4 个字。{行号, 行内字号} 选中 line_data 的一个字。
  reg [31:0] line_data [0:7];
  reg [26:0] line_tag  [0:1];
  reg [1:0]  line_valid;

  localparam [1:0] IDLE = 2'd0;
  localparam [1:0] ADDR = 2'd1;
  localparam [1:0] DATA = 2'd2;
  localparam [1:0] RESP = 2'd3;

  reg [1:0] fill_state;

  // 从未命中到响应结束，只处理这一笔请求。
  reg       fill_line;
  reg [1:0] fill_req_word;    // IFU 最初请求的字，填充期间保持不变
  reg [1:0] fill_word_index;  // 当前 AXI 传输的字，整行读取时从 0 数到 3
  reg       fill_cacheable;
  reg       fill_use_burst;
  reg       fill_error;
  reg       fill_cancell;

  // 2. 请求地址与命中判断
  wire [26:0] req_tag  = req_addr[31:5];
  wire        req_line = req_addr[4];
  wire [1:0]  req_word = req_addr[3:2];

  // 可缓存区域读整行，其余地址只读请求的一个字。
  wire req_cacheable;
  wire req_use_burst;
`ifdef ysyx_25110284_NPC_TARGET
  assign req_cacheable = (req_addr >= 32'h8000_0000 && req_addr < 32'ha000_0000);
  assign req_use_burst = req_cacheable;
`elsif ysyx_25110284_SOC_TARGET
  // SoC 只有 SDRAM 使用四拍 burst，Flash 等区域逐字读。
  assign req_use_burst = (req_addr >= 32'ha000_0000 && req_addr < 32'ha800_0000);
  assign req_cacheable = req_use_burst ||
      (req_addr >= 32'h2000_0000 && req_addr < 32'h2000_1000) ||
      (req_addr >= 32'h3000_0000 && req_addr < 32'h4000_0000) ||
      (req_addr >= 32'h8000_0000 && req_addr < 32'h8040_0000) ||
      (req_addr >= 32'hc000_0000);
`else
  assign req_cacheable = 1'b0;
  assign req_use_burst = 1'b0;
`endif

  // IDLE 查当前请求。填充期间用锁存的行号和目标字，避免受新 PC 影响。
  wire        line      = (fill_state == IDLE) ? req_line : fill_line;
  wire [1:0]  resp_word = (fill_state == IDLE) ? req_word : fill_req_word;
  wire [26:0] tag       = line_tag[line];

  wire cancel     = flush || fence_icache_flush;
  wire req_hit    = req_cacheable && line_valid[line] && (tag == req_tag);
  // 命中要当拍交付，未命中可以先接收请求。
  wire req_ready  = (fill_state == IDLE) && (req_hit ? resp_ready : 1'b1);
  wire req_fire   = req_valid && req_ready && !cancel;

  // 3. 填充状态机。只有 DATA 状态拉高 RREADY。
  wire last_word      = (fill_word_index == 2'd3);
  wire fill_cancelled = cancel || fill_cancell;

  // beat_fire 时才判断本次读取是否结束。取消后，burst 仍要收到 RLAST，
  // 单字读收完当前字就停。旁路只读一个字。
  wire fill_done = fill_use_burst ? axi_s2m.rlast :
                   (!fill_cacheable || last_word || fill_cancelled);

  // 合并之前和本拍的错误。四拍 burst 的 RLAST 应与最后一个字同时到达。
  wire fill_failed = fill_error || axi_s2m.rresp[1] ||
                     (fill_use_burst && (axi_s2m.rlast != last_word));


  always @(*) begin
    axi_m2s = '0;
    axi_m2s.arvalid = (fill_state == ADDR);
    axi_m2s.araddr  = {tag, line, fill_word_index, 2'b00};
    axi_m2s.arlen   = fill_use_burst ? 8'd3 : 8'd0;
    axi_m2s.arsize  = 3'b010;  // 每拍 4 字节
    axi_m2s.arburst = 2'b01;   // INCR
    axi_m2s.rready  = (fill_state == DATA);
  end


  reg [1:0] next_state, next_line_valid;
  reg       next_line, next_cacheable, next_use_burst;
  reg [1:0] next_req_word, next_word_index;
  reg       next_error, next_cancell;
  reg       fill_start, beat_fire;  // 分别使能 tag 写入和数据写入

  always @(*) begin
    // 默认保持原值。fence.i 在任何状态下都使两行失效。
    next_state      = fill_state;
    next_line_valid = fence_icache_flush ? 2'b00 : line_valid;
    next_line       = fill_line;
    next_req_word   = fill_req_word;
    next_word_index = fill_word_index;
    next_cacheable  = fill_cacheable;
    next_use_burst  = fill_use_burst;
    next_error      = fill_error;
    next_cancell    = fill_cancell;
    fill_start      = 1'b0;
    beat_fire       = 1'b0;

    resp_valid = 1'b0;
    resp_inst  = line_data[{line, resp_word}];
    resp_error = 1'b0;

    case (fill_state)
      IDLE: begin
        // 命中当拍返回。未命中先写 tag、使旧行失效，再从行首发起读取。
        resp_valid = req_fire && req_hit;
        fill_start = req_fire && !req_hit;
        if (fill_start) begin
          next_line_valid[line] = 1'b0;
          next_line       = req_line;
          next_req_word   = req_word;
          next_word_index = req_cacheable ? 2'd0 : req_word;  // 旁路只读目标字
          next_cacheable  = req_cacheable;
          next_use_burst  = req_use_burst;
          next_error      = 1'b0;
          next_cancell    = 1'b0;
          next_state      = ADDR;
        end
      end

      ADDR: begin
        // 即使请求取消，也要保持 ARVALID 直到地址握手。
        next_cancell = fill_cancelled;
        if (axi_s2m.arready)
          next_state = DATA;
      end

      DATA: begin
        next_cancell = fill_cancelled;
        beat_fire = axi_s2m.rvalid;
        if (beat_fire) begin
          // 写入当前字，累计错误。未读完时继续收 burst 或发下一个单字地址。
          next_error = fill_failed;
          if (!fill_done) begin
            next_word_index = fill_word_index + 2'd1;
            next_state = fill_use_burst ? DATA : ADDR;
          end else if (fill_cancelled) begin
            // 已取消的读取只收尾，不返回指令，也不置有效位。
            next_cancell = 1'b0;
            next_state = IDLE;
          end else begin
            // 只有成功填满的行才能命中。若目标字刚到，直接从 AXI 返回。
            if (fill_cacheable && !fill_failed)
            next_line_valid[line] = 1'b1;
            resp_valid = 1'b1;
            resp_error = fill_failed;
            if (fill_word_index == fill_req_word)
              resp_inst = axi_s2m.rdata;
            next_state = resp_ready ? IDLE : RESP;
          end
        end
      end

      RESP: begin
        // 最后一拍 IFU 没接收，保持已保存的指令和错误标志。
        resp_valid = !cancel;
        resp_error = fill_error;
        if (resp_ready || cancel)
          next_state = IDLE;
      end

      default: next_state = IDLE;
    endcase
  end

  // 以下只负责复位和锁存，不再判断状态。
  always @(posedge clk or posedge rst) begin
    if (rst) begin
      line_valid      <= 2'b00;
      fill_state      <= IDLE;
      fill_line       <= 1'b0;
      fill_req_word   <= 2'd0;
      fill_word_index <= 2'd0;
      fill_cacheable  <= 1'b0;
      fill_use_burst  <= 1'b0;
      fill_error      <= 1'b0;
      fill_cancell    <= 1'b0;
    end else begin
      line_valid      <= next_line_valid;
      fill_state      <= next_state;
      fill_line       <= next_line;
      fill_req_word   <= next_req_word;
      fill_word_index <= next_word_index;
      fill_cacheable  <= next_cacheable;
      fill_use_burst  <= next_use_burst;
      fill_error      <= next_error;
      fill_cancell    <= next_cancell;
    end
  end

  // tag 和数据只在时钟沿写入，无需复位。旁路也借用这行，但不会置有效位。
  always @(posedge clk) begin
    if (fill_start)
      line_tag[line] <= req_tag;
    if (beat_fire)
      line_data[{line, fill_word_index}] <= axi_s2m.rdata;
  end

  // 4. 仿真观察与统计
`ifndef YOSYS
  assign PCTrace_lookup_phase = req_fire;
  assign PCTrace_hit_resp_phase = 1'b0;
  wire miss_resp = resp_valid && (fill_state != IDLE);
  assign PCTrace_fill_resp_phase = miss_resp && fill_cacheable;
  assign PCTrace_bypass_resp_phase = miss_resp && !fill_cacheable;

`ifdef ysyx_25110284_RTL_STATISTICS
  assign STA_cache_result =
      (req_fire && req_hit)                   ? 2'd1 :
      (req_fire && req_cacheable && !req_hit) ? 2'd2 :
      (req_fire && !req_cacheable)            ? 2'd3 :
                                                2'd0;
  assign STA_miss_wait =
      fill_cacheable && (fill_state == ADDR || fill_state == DATA);
`endif
`endif

endmodule
