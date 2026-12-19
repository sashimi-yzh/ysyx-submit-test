`include "NPC_defines.v"

// AXI4 UART transmit register. Only single-beat transactions are implemented.
// A write to 0x1000_0000 prints the low byte in simulation.
module ysyx_25110284_AXI_UART (
  input  clk,
  input  rst,

  //总线接口
  input  axi_m2s_bundle_t axi_m2s,
  output axi_s2m_bundle_t axi_s2m
);

  //参数
  localparam RESP_OKAY   = 2'b00;
  localparam RESP_SLVERR = 2'b10;
  localparam UART_ADDR   = 32'h1000_0000;

  //读响应
  reg        rvalid_r;
  reg [31:0] rdata_r;
  reg [1:0]  rresp_r;
  //写事务
  reg        bvalid_r;
  reg [1:0]  bresp_r;
  reg [31:0] awaddr_r;
  reg [31:0] wdata_r;
  reg [3:0]  wstrb_r;
  reg        aw_done;
  reg        w_done;

  wire aw_fire = axi_m2s.awvalid & axi_s2m.awready;
  wire w_fire  = axi_m2s.wvalid  & axi_s2m.wready;

  wire write_ready = (aw_done | aw_fire) & (w_done | w_fire) & !bvalid_r;

  wire [31:0] write_addr = aw_fire ? axi_m2s.awaddr : awaddr_r;
  wire [31:0] write_data = w_fire ? axi_m2s.wdata : wdata_r;
  wire [3:0]  write_strb = w_fire ? axi_m2s.wstrb : wstrb_r;

  wire uart_write = (write_addr == UART_ADDR) & |write_strb;

  //总线响应
  always @(*) begin
    axi_s2m = '0;
    axi_s2m.arready = !rvalid_r;
    axi_s2m.rvalid  = rvalid_r;
    axi_s2m.rdata   = rdata_r;
    axi_s2m.rresp   = rresp_r;
    axi_s2m.rlast   = 1'b1;
    axi_s2m.awready = !aw_done & !bvalid_r;
    axi_s2m.wready  = !w_done & !bvalid_r;
    axi_s2m.bvalid  = bvalid_r;
    axi_s2m.bresp   = bresp_r;
  end

  //总线状态机
  always @(posedge clk or posedge rst) begin
    if (rst) begin
      rvalid_r <= 1'b0;
      rdata_r <= 32'b0;
      rresp_r <= RESP_OKAY;
      bvalid_r <= 1'b0;
      bresp_r <= RESP_OKAY;
      awaddr_r <= 32'b0;
      wdata_r <= 32'b0;
      wstrb_r <= 4'b0;
      aw_done <= 1'b0;
      w_done <= 1'b0;
    end else begin
      if (axi_m2s.arvalid & axi_s2m.arready) begin
        rdata_r <= 32'b0;
        rresp_r <= (axi_m2s.araddr == UART_ADDR) ? RESP_OKAY : RESP_SLVERR;
        rvalid_r <= 1'b1;
      end else if (rvalid_r & axi_m2s.rready) begin
        rvalid_r <= 1'b0;
      end

      if (aw_fire) begin
        awaddr_r <= axi_m2s.awaddr;
        aw_done <= 1'b1;
      end
      if (w_fire) begin
        wdata_r <= axi_m2s.wdata;
        wstrb_r <= axi_m2s.wstrb;
        w_done <= 1'b1;
      end
      if (write_ready) begin
`ifdef ysyx_25110284_SIMULATION
        if (uart_write) begin
          if (write_strb[0]) $write("%c", write_data[7:0]);
          if (write_strb[1]) $write("%c", write_data[15:8]);
          if (write_strb[2]) $write("%c", write_data[23:16]);
          if (write_strb[3]) $write("%c", write_data[31:24]);
        end
`endif
        bresp_r <= uart_write ? RESP_OKAY : RESP_SLVERR;
        bvalid_r <= 1'b1;
        aw_done <= 1'b0;
        w_done <= 1'b0;
      end else if (bvalid_r & axi_m2s.bready) begin
        bvalid_r <= 1'b0;
      end
    end
  end

endmodule
