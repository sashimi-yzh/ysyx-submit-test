// 单读单写存储阵列，可选组合读或同步读。
module ysyx_25080230_mem_1r1w #(
  parameter int unsigned Width = 32,
  parameter int unsigned Depth = 16,
  parameter bit CombRead = 1'b0,
  localparam int unsigned AddrW = (Depth > 1) ? $clog2(Depth) : 1
) (
  input logic clk_i,

  input  logic             ren_i,
  input  logic [AddrW-1:0] raddr_i,
  output logic [Width-1:0] rdata_o,

  input logic             wen_i,
  input logic [AddrW-1:0] waddr_i,
  input logic [Width-1:0] wdata_i
);

  logic [Width-1:0] mem[Depth];
  logic [AddrW-1:0] mem_raddr;
  logic [AddrW-1:0] mem_waddr;

  // 深度为一时把读写地址固定到唯一的表项，端口仍保留一位。
  assign mem_raddr = (Depth == 1) ? '0 : raddr_i;
  assign mem_waddr = (Depth == 1) ? '0 : waddr_i;

  for (genvar i = 0; i < Depth; i++) begin : gen_word
    always_ff @(posedge clk_i) begin
      if (wen_i && (mem_waddr == AddrW'(i))) mem[i] <= wdata_i;
    end
  end

  if (CombRead) begin : gen_comb_read
    assign rdata_o = mem[mem_raddr];

    logic unused_ren;
    assign unused_ren = ren_i;
  end else begin : gen_sync_read
    // 同步读在使能时采样，否则保留上一次读出的值。
    always_ff @(posedge clk_i) begin
      if (ren_i) rdata_o <= mem[mem_raddr];
    end
  end

  if (Depth == 1) begin : gen_unused_addr
    logic unused_addr;
    assign unused_addr = ^{raddr_i[0], waddr_i[0]};
  end

endmodule
