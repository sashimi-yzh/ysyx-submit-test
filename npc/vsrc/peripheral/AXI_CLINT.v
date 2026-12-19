`include "NPC_defines.v"

// AXI4 CLINT timer. Only mtime and single-beat transactions are implemented.
module ysyx_25110284_AXI_CLINT (
  input  clk,
  input  rst,
  input  [63:0] mtime,

  //总线接口
  input  axi_m2s_bundle_t axi_m2s,
  output axi_s2m_bundle_t axi_s2m
);

  //响应编码
  localparam RESP_OKAY       = 2'b00;
  localparam RESP_SLVERR     = 2'b10;

`ifdef ysyx_25110284_NPC_TARGET
  localparam UPTIME_LO_ADDR  = 32'h1000_0018;
  localparam UPTIME_HI_ADDR  = 32'h1000_001c;
`elsif ysyx_25110284_SOC_TARGET
  localparam UPTIME_LO_ADDR  = 32'h0200_0018;
  localparam UPTIME_HI_ADDR  = 32'h0200_001c;
`endif

  //读响应
  reg        rvalid_r;
  reg [31:0] rdata_r;
  reg [1:0]  rresp_r;

  //写响应
  reg        bvalid_r;
  reg [1:0]  bresp_r;

  reg        aw_done;
  reg        w_done;

  wire aw_fire = axi_m2s.awvalid & axi_s2m.awready;
  wire w_fire  = axi_m2s.wvalid  & axi_s2m.wready;
  wire write_ready = (aw_done | aw_fire) & (w_done | w_fire) & !bvalid_r;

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
      aw_done <= 1'b0;
      w_done <= 1'b0;
    end else begin
      // AR 握手时锁存数据，RREADY 为低时计数器仍可继续运行。
      if (axi_m2s.arvalid & axi_s2m.arready) begin
        // SoC 同时支持 CLINT 的 mtime 偏移和本地 AM 的旧地址。
        case (axi_m2s.araddr)
`ifdef ysyx_25110284_SOC_TARGET
          32'h0200_bff8,
`endif
          UPTIME_LO_ADDR: begin
            rdata_r <= mtime[31:0];
            rresp_r <= RESP_OKAY;
          end
`ifdef ysyx_25110284_SOC_TARGET
          32'h0200_bffc,
`endif
          UPTIME_HI_ADDR: begin
            rdata_r <= mtime[63:32];
            rresp_r <= RESP_OKAY;
          end
          default: begin
            rdata_r <= 32'b0;
            rresp_r <= RESP_SLVERR;
          end
        endcase
        rvalid_r <= 1'b1;
      end else if (rvalid_r & axi_m2s.rready) begin
        rvalid_r <= 1'b0;
      end

      if (aw_fire) begin
        aw_done <= 1'b1;
      end
      if (w_fire) begin
        w_done <= 1'b1;
      end
      if (write_ready) begin
        bresp_r <= RESP_SLVERR;
        bvalid_r <= 1'b1;
        aw_done <= 1'b0;
        w_done <= 1'b0;
      end else if (bvalid_r & axi_m2s.bready) begin
        bvalid_r <= 1'b0;
      end
    end
  end

endmodule
