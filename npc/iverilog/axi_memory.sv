// Icarus 测试使用的 AXI 内存模型，包含 RAM、启动跳板和 UART。
`timescale 1ns / 1ps

module axi_memory (
  input wire clock, reset,
  output wire awready,
  input wire awvalid,
  input wire [31:0] awaddr,
  input wire [3:0] awid,
  input wire [7:0] awlen,
  input wire [2:0] awsize,
  input wire [1:0] awburst,
  output wire wready,
  input wire wvalid,
  input wire [31:0] wdata,
  input wire [3:0] wstrb,
  input wire wlast, bready,
  output reg bvalid,
  output wire [1:0] bresp,
  output reg [3:0] bid,
  output wire arready,
  input wire arvalid,
  input wire [31:0] araddr,
  input wire [3:0] arid,
  input wire [7:0] arlen,
  input wire [2:0] arsize,
  input wire [1:0] arburst,
  input wire rready,
  output reg rvalid,
  output wire [1:0] rresp,
  output reg [31:0] rdata,
  output reg rlast,
  output reg [3:0] rid
);
  localparam [31:0] RamBase = 32'h80000000;
  localparam integer RamSize = 128 * 1024 * 1024;
  localparam [31:0] UartBase = 32'h10000000;
  localparam [31:0] BootBase = 32'h30000000;
  localparam integer GprCount = `RISCV_CORE_RVE ? 16 : 32;

  reg [31:0] ram [0:RamSize / 4 - 1];
  reg [7:0] uart [0:7];

  string image_path;
  integer fd, loaded;
  initial begin
    if ($value$plusargs("image=%s", image_path)) begin end
    fd = $fopen(image_path, "rb");
    loaded = $fread(ram, fd);
    $fclose(fd);
    // 按字读入的镜像需反转字节顺序，匹配处理器的小端布局。
    for (integer i = 0; i < (loaded + 3) / 4; i = i + 1)
      ram[i] = {ram[i][7:0], ram[i][15:8], ram[i][23:16], ram[i][31:24]};
    $display("Loaded %s (%0d bytes) at %08x", image_path, loaded, RamBase);
    for (integer i = 0; i < 8; i = i + 1) uart[i] = 0;
  end

  function automatic [31:0] read_word(input reg [31:0] addr);
    reg [31:0] aligned;
    begin
      aligned = addr & 32'hfffffffc;
      if (aligned >= RamBase && aligned - RamBase < RamSize)
        read_word = ram[(aligned - RamBase) >> 2];
      // 启动区提供跳转到 RAM 的两条指令，测试镜像从 RAM 开始执行。
      else if (aligned >= BootBase && aligned - BootBase < 4096) begin
        case (aligned - BootBase)
          0: read_word = 32'h800002b7;
          4: read_word = 32'h00028067;
          default: read_word = 32'h00000013;
        endcase
      end else if (aligned >= UartBase && aligned < UartBase + 8) begin
        read_word = 0;
        for (integer lane = 0; lane < 4; lane = lane + 1) begin
          case (aligned + lane - UartBase)
            0: read_word[8*lane +: 8] = uart[3][7] ? uart[0] : 8'h00;
            2: read_word[8*lane +: 8] = 8'h01;
            5: read_word[8*lane +: 8] = 8'h60;
            default: read_word[8*lane +: 8] = uart[aligned + lane - UartBase];
          endcase
        end
      end else read_word = 'x;
    end
  endfunction

  reg [31:0] frame_base, saved_a0, saved_cause;
  integer frame_slot = 0;
  // 从异常处理程序保存的栈帧提取 a0、mcause 和 mepc，判定 EBREAK 测试结果。
  task automatic observe_trap(input reg [31:0] addr, data, input reg [3:0] strb);
    begin
      // 通过连续的整字写地址识别异常栈帧，遇到不同序列时重新同步。
      if (strb != 4'hf || addr != frame_base + 4*frame_slot || frame_slot == 0) begin
        frame_base = addr - 4;
        frame_slot = (strb == 4'hf) ? 3 : 0;
      end else begin
        if (frame_slot == 10) saved_a0 = data;
        if (frame_slot == GprCount) saved_cause = data;
        if (frame_slot == GprCount + 2) begin
          if ((saved_cause === 32'd3) && (read_word(data) === 32'h00100073)) begin
            if (saved_a0 !== 32'b0) $fatal(1, "FAIL: a0=%08x, pc=%08x", saved_a0, data);
            $display("PASS: a0=0, pc=%08x", data);
            $finish;
          end
          frame_slot = 0;
        end else frame_slot = frame_slot + 1;
      end
    end
  endtask

  task automatic write_word(input reg [31:0] addr, data, input reg [3:0] strb);
    reg [31:0] byte_addr;
    begin
      for (integer lane = 0; lane < 4; lane = lane + 1) begin
        if (strb[lane]) begin
          byte_addr = (addr & 32'hfffffffc) + lane;
          if (byte_addr >= RamBase && byte_addr - RamBase < RamSize)
            ram[(byte_addr - RamBase) >> 2][8*lane +: 8] = data[8*lane +: 8];
          else if (byte_addr >= UartBase && byte_addr < UartBase + 8) begin
            if (byte_addr == UartBase && !uart[3][7]) begin
              $write("%c", data[8*lane +: 8]);
              $fflush();
            end else uart[byte_addr - UartBase] = data[8*lane +: 8];
          end
        end
      end
      observe_trap(addr, data, strb);
    end
  endtask

  reg [31:0] read_addr, read_wrap_mask, write_addr;
  reg [7:0] read_left;
  reg [2:0] read_size;
  reg write_pending;
  // 回绕读需要保留突发范围以上的地址位，只在掩码内递增。
  wire [31:0] next_read_addr = (read_addr & ~read_wrap_mask) |
      ((read_addr + (1 << read_size)) & read_wrap_mask);
  assign arready = !reset && !rvalid;
  assign awready = !reset && !write_pending && !bvalid;
  // 模型先锁存写地址，再接收单拍写数据。
  assign wready = !reset && write_pending && !bvalid;
  assign rresp = 2'b00;
  assign bresp = 2'b00;

  always @(posedge clock) begin
    if (reset) begin
      rvalid <= 0;
      rlast <= 0;
      rdata <= 0;
      rid <= 0;
      bvalid <= 0;
      bid <= 0;
      write_pending <= 0;
      frame_slot = 0;
    end else begin
      if (arvalid && arready) begin
        read_addr <= araddr;
        read_wrap_mask <= (arburst == 2'b10) ? ((arlen + 1) << arsize) - 1 : 32'hffffffff;
        read_left <= arlen;
        read_size <= arsize;
        rdata <= read_word(araddr);
        rid <= arid;
        rlast <= (arlen == 0);
        rvalid <= 1;
      end else if (rvalid && rready) begin
        if (rlast) begin
          rvalid <= 0;
          rlast <= 0;
        end else begin
          read_addr <= next_read_addr;
          read_left <= read_left - 1;
          rdata <= read_word(next_read_addr);
          rlast <= (read_left == 1);
        end
      end

      if (awvalid && awready) begin
        write_addr <= awaddr;
        bid <= awid;
        write_pending <= 1;
      end
      if (wvalid && wready) begin
        write_word(write_addr, wdata, wstrb);
        write_pending <= 0;
        bvalid <= 1;
      end else if (bvalid && bready) bvalid <= 0;
    end
  end
endmodule
