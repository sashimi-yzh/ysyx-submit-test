`include "NPC_defines.v"

// AXI4 interconnect: two masters (IFU/LSU), two slaves (CLINT/MEM).
// It arbitrates the master and decodes the target slave in one FSM.
module ysyx_25110284_AXI_Interconnect (
  input  clk,
  input  rst,
  input  [63:0] mtime,

  //IFU master
  input  axi_m2s_bundle_t ifu_m2s,
  output axi_s2m_bundle_t ifu_s2m,

  //LSU master
  input  axi_m2s_bundle_t lsu_m2s,
  output axi_s2m_bundle_t lsu_s2m,

  //外部 SoC slave
  output axi_m2s_bundle_t soc_m2s,
  input  axi_s2m_bundle_t soc_s2m
);

  //设备侧信号
  axi_m2s_bundle_t clint_m2s;
  axi_s2m_bundle_t clint_s2m;
  axi_m2s_bundle_t mem_m2s;
  axi_s2m_bundle_t mem_s2m;

  // 一次处理一笔事务。仲裁与请求可在同一拍完成，响应结束后再仲裁。
  localparam S_IDLE       = 3'd0;
  localparam S_READ_ADDR  = 3'd1;
  localparam S_READ_RESP  = 3'd2;
  localparam S_WRITE_REQ  = 3'd3;
  localparam S_WRITE_RESP = 3'd4;

  // owner：当前这笔事务属于哪个主机，决定响应应该返回给谁。
  localparam OWNER_IFU   = 1'b0;
  localparam OWNER_LSU   = 1'b1;

  // target：当前地址译码出的目标从机。
  localparam TARGET_MEM   = 2'd0;
  localparam TARGET_CLINT = 2'd1;
  localparam TARGET_ERR   = 2'd2;

  localparam RESP_DECERR = 2'b11;

  //NPC使用：是否为内存地址(ROM/CLINT/VGA)
  function is_mem_addr;
    input [31:0] addr;
    begin
      is_mem_addr =
          (addr >= 32'h8000_0000) |     //ROM
          ((addr >= 32'h1000_0000) &&   //UART: handled by pmem DPI
           (addr <  32'h1000_0010)) |
          (addr == 32'h1000_0100) |     //VGA
          (addr == 32'h1000_0104);
    end
  endfunction

  //NPC与SOC共用：是否为CLINT地址
  function is_clint_addr;
`ifdef  ysyx_25110284_NPC_TARGET
    input [31:0] addr;
    begin
      is_clint_addr = (addr == 32'h1000_0018) | (addr == 32'h1000_001c);
    end
`elsif ysyx_25110284_SOC_TARGET
    input [31:0] addr;
    begin
      is_clint_addr = (addr >= 32'h0200_0000) & (addr < 32'h0200_FFFF);
    end
`endif
  endfunction

  //根据地址译码出目标从机
  function [1:0] decode_target;
    input [31:0] addr;
`ifdef  ysyx_25110284_NPC_TARGET
    begin
      if (is_clint_addr(addr)) decode_target = TARGET_CLINT;
      else if (is_mem_addr(addr)) decode_target = TARGET_MEM;
      else decode_target = TARGET_ERR;
    end
`elsif ysyx_25110284_SOC_TARGET
    begin
      if (is_clint_addr(addr)) decode_target = TARGET_CLINT;   // 本地 CLINT
      else decode_target = TARGET_MEM;     // 其余全部交给 ysyxSoC 总线
    end
`endif
  endfunction


  reg [2:0] state;
  // 锁存当前事务的主机和目标，防止等待响应期间被其他请求改变。
  reg       owner;
  reg       last_grant;
  reg [1:0] target;
  reg       aw_done;
  reg       w_done;

  //LSU请求
  wire lsu_req = lsu_m2s.arvalid |     //load
                (lsu_m2s.awvalid & lsu_m2s.wvalid);   //store
  //IFU请求
  wire ifu_req = ifu_m2s.arvalid;

  //只有一方请求时直接选择该方；双方同时请求时轮流选择
  wire ifu_win = ifu_req && (!lsu_req || last_grant == OWNER_LSU);
  wire lsu_win = lsu_req && (!ifu_req || last_grant == OWNER_IFU);

  // 空闲时直接转发仲裁结果。遇到背压后锁定主机和目标，直到响应结束。
  wire idle = state == S_IDLE;
  wire grant_read = ifu_win || (lsu_win && lsu_m2s.arvalid);
  wire [2:0] phase = !idle ? state :
                     grant_read ? S_READ_ADDR :
                     lsu_win ? S_WRITE_REQ : S_IDLE;
  wire active_owner = idle ? lsu_win : owner;
  wire [1:0] active_target = !idle ? target :
      ifu_win ? decode_target(ifu_m2s.araddr) :
      lsu_m2s.arvalid ? decode_target(lsu_m2s.araddr) : decode_target(lsu_m2s.awaddr);

  wire ar_fire = (active_owner == OWNER_IFU)
               ? ifu_m2s.arvalid && ifu_s2m.arready
               : lsu_m2s.arvalid && lsu_s2m.arready;
  wire aw_complete = aw_done || (lsu_m2s.awvalid && lsu_s2m.awready);
  wire w_complete  = w_done  || (lsu_m2s.wvalid && lsu_s2m.wready);

  always @(posedge clk or posedge rst) begin
    if (rst) begin
      state <= S_IDLE;
      owner <= OWNER_IFU;
      last_grant <= OWNER_LSU;
      target <= TARGET_ERR;
      aw_done <= 1'b0;
      w_done <= 1'b0;
    end else begin
      if (idle && (ifu_win || lsu_win)) begin
        owner <= active_owner;
        target <= active_target;
      end
      case (phase)
        S_IDLE: state <= S_IDLE;
        S_READ_ADDR: begin
          state <= ar_fire ? S_READ_RESP : S_READ_ADDR;
        end
        S_READ_RESP: begin
          //R握手
          if (((owner == OWNER_IFU) ? ifu_s2m.rvalid : lsu_s2m.rvalid) &
              ((owner == OWNER_IFU) ? ifu_m2s.rready : lsu_m2s.rready)) begin
            if ((owner == OWNER_IFU) ? ifu_s2m.rlast : lsu_s2m.rlast) begin
              last_grant <= owner;
              state <= S_IDLE;
            end
          end
        end
        S_WRITE_REQ: begin
          // AW 和 W 可以分拍握手，已完成的通道不再发出请求。
          aw_done <= aw_complete;
          w_done  <= w_complete;
          state <= (aw_complete && w_complete) ? S_WRITE_RESP : S_WRITE_REQ;
        end
        S_WRITE_RESP: begin
          //B响应
          if (lsu_s2m.bvalid & lsu_m2s.bready) begin
            aw_done <= 1'b0;
            w_done <= 1'b0;
            last_grant <= OWNER_LSU;
            state <= S_IDLE;
          end
        end
        default: begin
          state <= S_IDLE;
          owner <= OWNER_IFU;
          target <= TARGET_ERR;
          aw_done <= 1'b0;
          w_done <= 1'b0;
        end
      endcase
    end
  end

  //组合路由
  always @(*) begin
    ifu_s2m   = '0;
    lsu_s2m   = '0;
    clint_m2s = '0;
    mem_m2s   = '0;

    //未命中任何从机时返回 DECERR。
    ifu_s2m.rresp = RESP_DECERR;
    lsu_s2m.rresp = RESP_DECERR;
    lsu_s2m.bresp = RESP_DECERR;

    //写请求只可能来自LSU
    clint_m2s.awaddr  = lsu_m2s.awaddr;
    clint_m2s.awid    = lsu_m2s.awid;
    clint_m2s.awlen   = lsu_m2s.awlen;
    clint_m2s.awsize  = lsu_m2s.awsize;
    clint_m2s.awburst = lsu_m2s.awburst;
    clint_m2s.wdata   = lsu_m2s.wdata;
    clint_m2s.wstrb   = lsu_m2s.wstrb;
    clint_m2s.wlast   = lsu_m2s.wlast;
    mem_m2s.awaddr    = lsu_m2s.awaddr;
    mem_m2s.awid      = lsu_m2s.awid;
    mem_m2s.awlen     = lsu_m2s.awlen;
    mem_m2s.awsize    = lsu_m2s.awsize;
    mem_m2s.awburst   = lsu_m2s.awburst;
    mem_m2s.wdata     = lsu_m2s.wdata;
    mem_m2s.wstrb     = lsu_m2s.wstrb;
    mem_m2s.wlast     = lsu_m2s.wlast;

    case (phase)
      S_READ_ADDR: begin
        //AR读地址阶段：把当前 owner 的 ARVALID/ARADDR 转发给 target 从机，并把该从机的 ARREADY 返回给当前 owner
        case (active_target)
          TARGET_CLINT: begin
            if (active_owner == OWNER_IFU) begin
              clint_m2s.arvalid = ifu_m2s.arvalid;
              clint_m2s.araddr  = ifu_m2s.araddr;
              clint_m2s.arid    = ifu_m2s.arid;
              clint_m2s.arlen   = ifu_m2s.arlen;
              clint_m2s.arsize  = ifu_m2s.arsize;
              clint_m2s.arburst = ifu_m2s.arburst;
              ifu_s2m.arready   = clint_s2m.arready;
            end else begin
              clint_m2s.arvalid = lsu_m2s.arvalid;
              clint_m2s.araddr  = lsu_m2s.araddr;
              clint_m2s.arid    = lsu_m2s.arid;
              clint_m2s.arlen   = lsu_m2s.arlen;
              clint_m2s.arsize  = lsu_m2s.arsize;
              clint_m2s.arburst = lsu_m2s.arburst;
              lsu_s2m.arready   = clint_s2m.arready;
            end
          end
          TARGET_MEM: begin
            if (active_owner == OWNER_IFU) begin
              mem_m2s.arvalid = ifu_m2s.arvalid;
              mem_m2s.araddr  = ifu_m2s.araddr;
              mem_m2s.arid    = ifu_m2s.arid;
              mem_m2s.arlen   = ifu_m2s.arlen;
              mem_m2s.arsize  = ifu_m2s.arsize;
              mem_m2s.arburst = ifu_m2s.arburst;
              ifu_s2m.arready = mem_s2m.arready;
            end else begin
              mem_m2s.arvalid = lsu_m2s.arvalid;
              mem_m2s.araddr  = lsu_m2s.araddr;
              mem_m2s.arid    = lsu_m2s.arid;
              mem_m2s.arlen   = lsu_m2s.arlen;
              mem_m2s.arsize  = lsu_m2s.arsize;
              mem_m2s.arburst = lsu_m2s.arburst;
              lsu_s2m.arready = mem_s2m.arready;
            end
          end
          default: begin
            if (active_owner == OWNER_IFU) ifu_s2m.arready = 1'b1;
            else lsu_s2m.arready = 1'b1;
          end
        endcase
      end

      S_READ_RESP: begin
        // R读响应阶段：把 target 的 RVALID/RDATA/RRESP 转发给当前 owner，再把 owner 的 RREADY 返回给 target。
        case (target)
          TARGET_CLINT: begin
            if (owner == OWNER_IFU) begin
              ifu_s2m.rdata  = clint_s2m.rdata;
              ifu_s2m.rresp  = clint_s2m.rresp;
              ifu_s2m.rvalid = clint_s2m.rvalid;
              ifu_s2m.rlast  = clint_s2m.rlast;
              ifu_s2m.rid    = clint_s2m.rid;
              clint_m2s.rready = ifu_m2s.rready;
            end else begin
              lsu_s2m.rdata  = clint_s2m.rdata;
              lsu_s2m.rresp  = clint_s2m.rresp;
              lsu_s2m.rvalid = clint_s2m.rvalid;
              lsu_s2m.rlast  = clint_s2m.rlast;
              lsu_s2m.rid    = clint_s2m.rid;
              clint_m2s.rready = lsu_m2s.rready;
            end
          end
          TARGET_MEM: begin
            if (owner == OWNER_IFU) begin
              ifu_s2m.rdata  = mem_s2m.rdata;
              ifu_s2m.rresp  = mem_s2m.rresp;
              ifu_s2m.rvalid = mem_s2m.rvalid;
              ifu_s2m.rlast  = mem_s2m.rlast;
              ifu_s2m.rid    = mem_s2m.rid;
              mem_m2s.rready = ifu_m2s.rready;
            end else begin
              lsu_s2m.rdata  = mem_s2m.rdata;
              lsu_s2m.rresp  = mem_s2m.rresp;
              lsu_s2m.rvalid = mem_s2m.rvalid;
              lsu_s2m.rlast  = mem_s2m.rlast;
              lsu_s2m.rid    = mem_s2m.rid;
              mem_m2s.rready = lsu_m2s.rready;
            end
          end
          default: begin
            if (owner == OWNER_IFU) begin
              ifu_s2m.rvalid = 1'b1;
              ifu_s2m.rlast  = 1'b1;
            end else begin
              lsu_s2m.rvalid = 1'b1;
              lsu_s2m.rlast  = 1'b1;
            end
          end
        endcase
      end

      S_WRITE_REQ: begin
        // AW写请求阶段：只服务LSU，并分别路由AW与W两个独立通道
        case (active_target)
          //!aw_done和!w_done是为了防止重复发送AW/WVALID，导致从机接收两次同样的请求
          TARGET_CLINT: begin
            lsu_s2m.awready   = !aw_done & clint_s2m.awready;
            lsu_s2m.wready    = !w_done & clint_s2m.wready;
            clint_m2s.awvalid = !aw_done & lsu_m2s.awvalid;
            clint_m2s.wvalid  = !w_done & lsu_m2s.wvalid;
          end
          TARGET_MEM: begin
            lsu_s2m.awready = !aw_done & mem_s2m.awready;
            lsu_s2m.wready  = !w_done & mem_s2m.wready;
            mem_m2s.awvalid = !aw_done & lsu_m2s.awvalid;
            mem_m2s.wvalid  = !w_done & lsu_m2s.wvalid;
          end
          default: begin
            lsu_s2m.awready = !aw_done;
            lsu_s2m.wready  = !w_done;
          end
        endcase
      end

      S_WRITE_RESP: begin
        // B写响应阶段：把 target 的 BVALID/BRESP 转发给 LSU。
        case (target)
          TARGET_CLINT: begin
            lsu_s2m.bvalid  = clint_s2m.bvalid;
            lsu_s2m.bresp   = clint_s2m.bresp;
            lsu_s2m.bid     = clint_s2m.bid;
            clint_m2s.bready = lsu_m2s.bready;
          end
          TARGET_MEM: begin
            lsu_s2m.bvalid = mem_s2m.bvalid;
            lsu_s2m.bresp  = mem_s2m.bresp;
            lsu_s2m.bid    = mem_s2m.bid;
            mem_m2s.bready = lsu_m2s.bready;
          end
          default: begin
            lsu_s2m.bvalid = 1'b1;
          end
        endcase
      end

      default: begin
      end
    endcase
  end
  // 连接 CLINT
  ysyx_25110284_AXI_CLINT clint (
    .clk(clk),
    .rst(rst),
    .mtime(mtime),
    .axi_m2s(clint_m2s),
    .axi_s2m(clint_s2m)
  );

  //连接 MEM
`ifdef ysyx_25110284_SOC_TARGET
  always @(*) begin
    soc_m2s = mem_m2s;
    mem_s2m = soc_s2m;
  end
`elsif ysyx_25110284_NPC_TARGET
`ifdef YOSYS
  always @(*) begin
    soc_m2s = mem_m2s;
    mem_s2m = soc_s2m;
  end
`else
  assign soc_m2s = '0;
  ysyx_25110284_Memory #(.DATA_WIDTH(32)) mem (
    .clk(clk),
    .rst(rst),
    .axi_m2s(mem_m2s),
    .axi_s2m(mem_s2m)
  );
`endif
`endif

endmodule
