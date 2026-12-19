`include "NPC_defines.v"

module ysyx_25110284_Memory #(DATA_WIDTH = 32) (
  input  clk, input  rst,

  //总线接口
  input  axi_m2s_bundle_t axi_m2s,
  output axi_s2m_bundle_t axi_s2m
);

`ifdef __ICARUS__
  localparam [31:0] PMEM_BASE  = 32'h8000_0000;
  localparam integer PMEM_WORDS = 32 * 1024 * 1024;

  reg [31:0] pmem [0:PMEM_WORDS-1];
  reg [8*1024-1:0] mem_file;

  reg [DATA_WIDTH-1:0] rdata_r;
  reg        rvalid_r;
  reg        rlast_r;
  reg [7:0]  r_beats_left;
  reg [31:0] r_addr_q;
  reg        bvalid_r;
  reg [31:0] awaddr_r;
  reg [DATA_WIDTH-1:0] wdata_r;
  reg [DATA_WIDTH/8-1:0] wstrb_r;
  reg        aw_pending;
  reg        w_pending;

  initial begin
    if (!$value$plusargs("MEM_FILE=%s", mem_file)) begin
      $display("ERROR: missing +MEM_FILE=<hex>");
      $fatal;
    end
    $readmemh(mem_file, pmem);
  end

  function automatic [DATA_WIDTH-1:0] memory_read;
    input [31:0] addr;
    integer word_index;
    begin
      // 综合网表遵循讲义约定从 SoC 的 0x30000000 复位。
      // 先执行两条引导指令，再跳到 NPC 程序链接地址 0x80000000。
      if ((addr & 32'hffff_fff0) == 32'h3000_0000) begin
        case (addr[3:0])
          4'd0: memory_read = 32'h8000_02b7; // lui x5, 0x80000
          4'd4: memory_read = 32'h0002_8067; // jalr x0, 0(x5)
          default: memory_read = 32'h0000_0013; // nop
        endcase
      end else if ((addr & 32'hffff_fff8) == 32'h1000_0000) begin
        memory_read = (addr[7:0] == 8'h00) ? 32'h0000_00ff : 32'h0;
      end else if ((addr >= PMEM_BASE) &&
                   (addr <  PMEM_BASE + 32'h0800_0000)) begin
        word_index = (addr - PMEM_BASE) >> 2;
        memory_read = pmem[word_index];
      end else begin
        memory_read = 32'b0;
      end
    end
  endfunction

  task automatic memory_write;
    input [31:0] addr;
    input [DATA_WIDTH-1:0] data;
    input [DATA_WIDTH/8-1:0] strobe;
    integer word_index;
    begin
      if ((addr & 32'hffff_fff8) == 32'h1000_0000) begin
        if (addr[7:0] == 8'h00) begin
          if (strobe[0]) uart_emit(data[7:0]);
          if (strobe[1]) uart_emit(data[15:8]);
          if (strobe[2]) uart_emit(data[23:16]);
          if (strobe[3]) uart_emit(data[31:24]);
        end
      end else if ((addr >= PMEM_BASE) &&
                   (addr <  PMEM_BASE + 32'h0800_0000)) begin
        word_index = (addr - PMEM_BASE) >> 2;
        if (strobe[0]) pmem[word_index][7:0]   = data[7:0];
        if (strobe[1]) pmem[word_index][15:8]  = data[15:8];
        if (strobe[2]) pmem[word_index][23:16] = data[23:16];
        if (strobe[3]) pmem[word_index][31:24] = data[31:24];
      end
    end
  endtask

  task automatic uart_emit;
    input [7:0] character;
    begin
      $write("%c", character);
    end
  endtask

  always @(*) begin
    axi_s2m = '0;
    axi_s2m.arready = !rvalid_r;
    axi_s2m.rvalid  = rvalid_r;
    axi_s2m.rdata   = rdata_r;
    axi_s2m.rlast   = rlast_r;
    axi_s2m.awready = !aw_pending & !bvalid_r;
    axi_s2m.wready  = !w_pending & !bvalid_r;
    axi_s2m.bvalid  = bvalid_r;
  end

  wire aw_fire = axi_m2s.awvalid & axi_s2m.awready;
  wire w_fire  = axi_m2s.wvalid  & axi_s2m.wready;
  wire write_ready = (aw_pending | aw_fire) &
                     (w_pending | w_fire) & !bvalid_r;
  wire [31:0] write_addr =
      aw_fire ? axi_m2s.awaddr : awaddr_r;
  wire [DATA_WIDTH-1:0] write_data =
      w_fire ? axi_m2s.wdata : wdata_r;
  wire [DATA_WIDTH/8-1:0] write_strb =
      w_fire ? axi_m2s.wstrb : wstrb_r;

  always @(posedge clk or posedge rst) begin
    if (rst) begin
      rvalid_r <= 1'b0;
      rlast_r <= 1'b0;
      r_beats_left <= 8'b0;
      r_addr_q <= 32'b0;
      rdata_r <= 32'b0;
      bvalid_r <= 1'b0;
      awaddr_r <= 32'b0;
      wdata_r <= 32'b0;
      wstrb_r <= 4'b0;
      aw_pending <= 1'b0;
      w_pending <= 1'b0;
    end else begin
      if (axi_m2s.arvalid & axi_s2m.arready) begin
        rdata_r <= memory_read(axi_m2s.araddr);
        r_addr_q <= axi_m2s.araddr;
        r_beats_left <= axi_m2s.arlen;
        rlast_r <= (axi_m2s.arlen == 8'd0);
        rvalid_r <= 1'b1;
      end else if (rvalid_r & axi_m2s.rready) begin
        if (rlast_r) begin
          rvalid_r <= 1'b0;
        end else begin
          rdata_r <= memory_read(r_addr_q + 32'd4);
          r_addr_q <= r_addr_q + 32'd4;
          r_beats_left <= r_beats_left - 8'd1;
          rlast_r <= (r_beats_left == 8'd1);
        end
      end

      if (aw_fire) begin
        awaddr_r <= axi_m2s.awaddr;
        aw_pending <= 1'b1;
      end
      if (w_fire) begin
        wdata_r <= axi_m2s.wdata;
        wstrb_r <= axi_m2s.wstrb;
        w_pending <= 1'b1;
      end
      if (write_ready) begin
        memory_write(write_addr, write_data, write_strb);
        bvalid_r <= 1'b1;
        aw_pending <= 1'b0;
        w_pending <= 1'b0;
      end else if (bvalid_r & axi_m2s.bready) begin
        bvalid_r <= 1'b0;
      end
    end
  end
`elsif ysyx_25110284_DPI
  //仿真存储接口
  import "DPI-C" function int  pmem_read_dpi (input int raddr);
  import "DPI-C" function void pmem_write_dpi(input int waddr, input int wdata, input byte wmask);

  //读事务状态
  reg [DATA_WIDTH-1:0] rdata_r;
  reg        rvalid_r;
  reg        rlast_r;
  reg [7:0]  r_beats_left;
  reg [31:0] r_addr_q;
  //写事务状态
  reg        bvalid_r;
  reg [31:0] awaddr_r;
  reg [DATA_WIDTH-1:0] wdata_r;
  reg [DATA_WIDTH/8-1:0] wstrb_r;
  reg        aw_pending;
  reg        w_pending;

  //总线响应
  always @(*) begin
    axi_s2m = '0;
    axi_s2m.arready = !rvalid_r;
    axi_s2m.rvalid  = rvalid_r;
    axi_s2m.rdata   = rdata_r;
    axi_s2m.rlast   = rlast_r;
    axi_s2m.awready = !aw_pending & !bvalid_r;
    axi_s2m.wready  = !w_pending & !bvalid_r;
    axi_s2m.bvalid  = bvalid_r;
  end

  wire aw_fire = axi_m2s.awvalid & axi_s2m.awready;
  wire w_fire  = axi_m2s.wvalid  & axi_s2m.wready;
  wire write_ready = (aw_pending | aw_fire) & (w_pending | w_fire) & !bvalid_r;
  wire [31:0] write_addr = aw_fire ? axi_m2s.awaddr : awaddr_r;
  wire [DATA_WIDTH-1:0] write_data = w_fire ? axi_m2s.wdata : wdata_r;
  wire [DATA_WIDTH/8-1:0] write_strb = w_fire ? axi_m2s.wstrb : wstrb_r;

  //总线状态机
  always @(posedge clk or posedge rst) begin
    if (rst) begin
      rvalid_r <= 1'b0;
      rlast_r <= 1'b0;
      r_beats_left <= 8'b0;
      r_addr_q <= 32'b0;
      rdata_r <= 32'b0;
      bvalid_r <= 1'b0;
      awaddr_r <= 32'b0;
      wdata_r <= 32'b0;
      wstrb_r <= 4'b0;
      aw_pending <= 1'b0;
      w_pending <= 1'b0;
    end else begin
      if (axi_m2s.arvalid & axi_s2m.arready) begin
        rdata_r  <= pmem_read_dpi(axi_m2s.araddr);
        r_addr_q <= axi_m2s.araddr;
        r_beats_left <= axi_m2s.arlen;
        rlast_r <= (axi_m2s.arlen == 8'd0);
        rvalid_r <= 1'b1;
      end else if (rvalid_r & axi_m2s.rready) begin
        if (rlast_r) begin
          rvalid_r <= 1'b0;
        end else begin
          rdata_r <= pmem_read_dpi(r_addr_q + 32'd4);
          r_addr_q <= r_addr_q + 32'd4;
          r_beats_left <= r_beats_left - 8'd1;
          rlast_r <= (r_beats_left == 8'd1);
        end
      end

      if (aw_fire) begin
        awaddr_r <= axi_m2s.awaddr;
        aw_pending <= 1'b1;
      end
      if (w_fire) begin
        wdata_r <= axi_m2s.wdata;
        wstrb_r <= axi_m2s.wstrb;
        w_pending <= 1'b1;
      end
      if (write_ready) begin
        pmem_write_dpi(write_addr, write_data, {4'b0, write_strb});
        bvalid_r <= 1'b1;
        aw_pending <= 1'b0;
        w_pending <= 1'b0;
      end else if (bvalid_r & axi_m2s.bready) begin
        bvalid_r <= 1'b0;
      end
    end
  end
`else
  assign axi_s2m = '0;
`endif
endmodule
