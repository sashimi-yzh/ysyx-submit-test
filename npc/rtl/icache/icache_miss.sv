// 缺失请求触发 AXI 回绕突发读，从请求所在字开始回填整行。
module ysyx_25080230_icache_miss
  import riscv_bus_pkg::*;
  import icache_pkg::*;
#(
  parameter int unsigned AddrWidth = ICacheAddrWidth,
  parameter int unsigned DataWidth = ICacheDataWidth,
  parameter int unsigned IdWidth = 4,
  parameter int unsigned AxiId = ICACHE_AXI_ID,
  parameter int unsigned BlockBytes = ICacheBlockBytes,
  localparam int unsigned BeatBytes = DataWidth / 8,
  localparam int unsigned WordCount = BlockBytes / BeatBytes,
  localparam int unsigned BeatIndexW = (WordCount > 1) ? $clog2(WordCount) : 1
) (
  input logic clk_i,
  input logic rst_ni,
  icache_miss_if.slave miss,
  icache_refill_if.master refill,
  axi4_if.master axi
);

  typedef enum logic [1:0] {
    RefillIdle,
    RefillSendAddress,
    RefillReceiveData
  } refill_state_e;

  typedef struct packed {
    logic [DataWidth-1:0] rdata;
    logic error;
  } rsp_t;

  refill_state_e refill_state_q;
  logic refill_active;
  logic response_pending;
  logic [AddrWidth-1:0] beat_addr_q;
  logic [BeatIndexW-1:0] beat_q;
  logic error_q;
  logic expected_last;
  logic beat_error;
  logic burst_done;
  logic rsp_push;
  rsp_t rsp_push_payload;
  logic unused_axi_write;

  // 地址按每拍字节数递增，仅在同一缓存行内回绕。
  function automatic logic [AddrWidth-1:0] next_beat_addr(input logic [AddrWidth-1:0] addr);
    return (addr & ~AddrWidth'(BlockBytes - 1)) |
        ((addr + AddrWidth'(BeatBytes)) & AddrWidth'(BlockBytes - 1));
  endfunction

  // 结合预期拍数、返回 ID 和 RLAST 校验突发响应。
  assign expected_last = beat_q == BeatIndexW'(WordCount - 1);

  assign beat_error = (axi.r_payload.resp != AXI4_RESP_OKAY) ||
      (axi.r_payload.id != IdWidth'(AxiId)) ||
      (axi.r_payload.last != expected_last);
  assign burst_done = axi.r_payload.last || expected_last;

  assign refill_active = refill_state_q != RefillIdle;
  assign response_pending = miss.rsp_valid;
  // 上一笔突发和首字响应均已处理，才接纳下一笔缺失。
  assign miss.req_ready = !refill_active && !response_pending;

  assign axi.awvalid = 1'b0;
  assign axi.aw_payload = '0;
  assign axi.wvalid = 1'b0;
  assign axi.w_payload = '0;
  assign axi.bready = 1'b0;
  assign axi.arvalid = refill_state_q == RefillSendAddress;
  assign axi.ar_payload = '{
    addr: beat_addr_q,
    id: IdWidth'(AxiId),
    len: 8'(WordCount - 1),
    size: 3'($clog2(BeatBytes)),
    // 单字行使用单拍递增读，多字行从关键字开始回绕读取。
    burst: (WordCount == 1) ? AXI4_BURST_INCR : AXI4_BURST_WRAP
  };
  assign axi.rready = refill_state_q == RefillReceiveData;

  assign refill.valid = refill_active || miss.req_fire;
  assign refill.addr = refill_active ? beat_addr_q : miss.req_payload.addr;
  assign refill.beat_valid = axi.r_fire;
  assign refill.payload = '{
    data: axi.r_payload.data,
    last: refill.beat_valid && burst_done,
    // 整行错误标记汇总此前各拍与当前拍的错误，使坏行无法生效。
    error: error_q || (refill.beat_valid && beat_error)
  };

  // 第一拍到达即可返回请求字，其余拍继续填入缓存。
  assign rsp_push = refill.beat_valid && (beat_q == '0);
  assign rsp_push_payload = '{rdata: beat_error ? '0 : axi.r_payload.data, error: beat_error};

  ysyx_25080230_stream_register #(
    .T(rsp_t)
) u_rsp_word (
    .clk_i,
    .rst_ni,
    .flush_i(1'b0),
    .valid_i(rsp_push),
    .ready_o(),
    .data_i(rsp_push_payload),
    .valid_o(miss.rsp_valid),
    .ready_i(miss.rsp_ready),
    .data_o(miss.rsp_payload)
);

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      refill_state_q <= RefillIdle;
      beat_addr_q <= '0;
      beat_q <= '0;
      error_q <= 1'b0;
    end else begin
      case (refill_state_q)
        RefillIdle: begin
          if (miss.req_fire) begin
            refill_state_q <= RefillSendAddress;
            beat_addr_q <= miss.req_payload.addr;
            beat_q <= '0;
            error_q <= 1'b0;
          end
        end
        RefillSendAddress: begin
          if (axi.ar_fire) refill_state_q <= RefillReceiveData;
        end
        RefillReceiveData: begin
          if (axi.r_fire) begin
            error_q <= error_q || beat_error;
            if (burst_done) refill_state_q <= RefillIdle;
            else begin
              beat_addr_q <= next_beat_addr(beat_addr_q);
              beat_q <= beat_q + BeatIndexW'(1);
            end
          end
        end
        default:;
      endcase
    end
  end

  assign unused_axi_write = ^{axi.awready, axi.aw_fire, axi.wready, axi.w_fire,
      axi.bvalid, axi.b_payload, axi.b_fire};

endmodule
