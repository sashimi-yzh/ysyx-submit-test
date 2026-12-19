module ysyx_25110284_RegisterFile #(
  parameter ADDR_WIDTH = 4,
  parameter DATA_WIDTH = 32
)(
  //写口
  input                   clk,
  input                   wen,
  input [ADDR_WIDTH-1:0]  waddr,
  input [DATA_WIDTH-1:0]  wdata,

  //读口
  input [ADDR_WIDTH-1:0]  raddr1,
  input [ADDR_WIDTH-1:0]  raddr2,
  output [DATA_WIDTH-1:0] rdata1,
  output [DATA_WIDTH-1:0] rdata2,
  output [DATA_WIDTH-1:0] rdata10
);

  // rf 保留按架构寄存器号读取的接口，x0 直接接零。
  localparam NUM_REGS = 1 << ADDR_WIDTH;
  wire [DATA_WIDTH-1:0] rf [0:NUM_REGS-1];
  assign rf[0] = '0;

  genvar i;
  generate
    for (i = 1; i < NUM_REGS; i = i + 1) begin : g_reg
      reg [DATA_WIDTH-1:0] data;
      always @(posedge clk) begin
        if (wen && waddr == i[ADDR_WIDTH-1:0])
          data <= wdata;
      end
      assign rf[i] = data;
    end
  endgenerate

  //组合读
  assign rdata1 = rf[raddr1];
  assign rdata2 = rf[raddr2];
  //a0 观察值
  assign rdata10 = rf[10];
endmodule
