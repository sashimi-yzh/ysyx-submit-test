`include "NPC_defines.v"

module ysyx_25110284_LSU (
  input clk, input rst,

  //EXU输入
  input ex_to_ls_valid,
  input ex_to_ls_bundle_t ex_to_ls_bits,

  //阻塞EXU
  output ls_to_ex_stall,
  //转发给ID
  output [31:0] ls_forward_data,
  output        ls_forward_ready,
  input exception_valid,

  //输出到WBU
  output reg ls_to_wb_valid,
  output var ls_to_wb_bundle_t ls_to_wb_bits,

  //总线接口
  output axi_m2s_bundle_t axi_m2s,
  input  axi_s2m_bundle_t axi_s2m

  //仿真观察
`ifndef YOSYS
  ,
  output [1:0] MTrace_complete,
  output [31:0] MTrace_wdata,
  output [3:0] MTrace_wmask
`ifdef ysyx_25110284_RTL_STATISTICS
  ,
  output [1:0] STA_lsu_access_type,
  output [1:0] STA_lsu_complete,
  output       STA_lsu_stalled
`endif
`endif
);

  //流水线输入
  wire [3:0] wmask;
  wire [31:0] store_data;
  wire [31:0] load_data;
  wire inst_decode_bundle_t idu_bundle = ex_to_ls_bits.idu_bundle;
  wire [5:0] op = idu_bundle.op;
  wire decoded_load =
      op == `ysyx_25110284_OP_LB || op == `ysyx_25110284_OP_LH || op == `ysyx_25110284_OP_LW ||
      op == `ysyx_25110284_OP_LBU || op == `ysyx_25110284_OP_LHU;
  wire decoded_store =
      op == `ysyx_25110284_OP_SB || op == `ysyx_25110284_OP_SH || op == `ysyx_25110284_OP_SW;
  wire byte_access =
      op == `ysyx_25110284_OP_LB || op == `ysyx_25110284_OP_LBU || op == `ysyx_25110284_OP_SB;
  wire half_access =
      op == `ysyx_25110284_OP_LH || op == `ysyx_25110284_OP_LHU || op == `ysyx_25110284_OP_SH;
  wire [31:0] addr = ex_to_ls_bits.result;

  ysyx_25110284_LoadStoreData load_store_data (
    .idu_bundle(idu_bundle),
    .addr(addr),
    .rs2_data(ex_to_ls_bits.store_or_csr_data),
    .rdata(axi_s2m.rdata),
    .load_data(load_data),
    .store_data(store_data),
    .wmask(wmask)
  );

  // LSU 事务状态：
  // IDLE    等待当前 load/store 发起请求；
  // WAIT_R  已完成读地址握手，等待读数据；
  // WAIT_B  已完成写地址和写数据握手，等待写响应。
  localparam LSU_IDLE   = 2'd0;
  localparam LSU_WAIT_R = 2'd1;
  localparam LSU_WAIT_B = 2'd2;

  reg [1:0] lsu_state;

  reg aw_done, w_done;

  wire [2:0] access_size =
      byte_access ? 3'b000 :
      half_access ? 3'b001 :
                    3'b010;

  //访问地址对齐检查
  wire access_misaligned =
      (decoded_load &&
       ((half_access && addr[0]) ||
        (!byte_access && !half_access && addr[1:0] != 2'b00))) ||
      (decoded_store &&
       ((half_access && addr[0]) ||
        (!byte_access && !half_access && addr[1:0] != 2'b00)));

  //地址对齐异常
  wire [3:0] addr_exception_cause =
      decoded_store ? 4'd6 : 4'd4; //cause 4：load地址非对齐，cause 6：store地址非对齐

  //地址对齐异常有效
  wire addr_exception_valid =
      ex_to_ls_valid && access_misaligned && !exception_valid;

  //访问有效：当前指令是 load/store，且 LSU 空闲，且没有异常或地址对齐错误
  wire access_valid =
      (lsu_state == LSU_IDLE) && ex_to_ls_valid &&
      (decoded_load || decoded_store) &&
      !ex_to_ls_bits.exception.valid &&
      !access_misaligned && !exception_valid;

  wire is_load  = access_valid && decoded_load;
  wire is_store = access_valid && decoded_store;

  // LSU 使用完整的五个 AXI 通道。当前只发起单拍事务，ID、ARLEN、AWLEN默认清零。
  always @(*) begin
    axi_m2s = '0;
    axi_m2s.arvalid = is_load;
    axi_m2s.araddr  = addr;
    axi_m2s.arsize  = access_size;
    axi_m2s.arburst = 2'b01;
    axi_m2s.rready  = (lsu_state == LSU_WAIT_R);

    axi_m2s.awvalid = is_store & !aw_done;
    axi_m2s.awaddr  = addr;
    axi_m2s.awsize  = access_size;
    axi_m2s.awburst = 2'b01;
    axi_m2s.wvalid  = is_store & !w_done;
    axi_m2s.wdata   = store_data;
    axi_m2s.wstrb   = wmask;
    axi_m2s.wlast   = 1'b1;
    axi_m2s.bready  = (lsu_state == LSU_WAIT_B);
  end

  wire lsu_ar_fire = axi_m2s.arvalid & axi_s2m.arready;
  wire lsu_aw_fire = axi_m2s.awvalid & axi_s2m.awready;
  wire lsu_w_fire  = axi_m2s.wvalid  & axi_s2m.wready;
  wire lsu_r_fire  = axi_s2m.rvalid & axi_m2s.rready;
  wire lsu_b_fire  = axi_s2m.bvalid & axi_m2s.bready;

  //总线异常：AXI响应错误
  wire load_bad  = lsu_r_fire & axi_s2m.rresp[1];
  wire store_bad = lsu_b_fire & axi_s2m.bresp[1];


  //load数据只在无错误的R通道握手时可用；其他指令的写回结果已经生成。
  assign ls_forward_ready =
      ex_to_ls_valid &&
      (!decoded_load ||
       (lsu_r_fire && !axi_s2m.rresp[1]));
  assign ls_forward_data = decoded_load ? load_data : ex_to_ls_bits.result;

  // 本周期结束后，AW和W是否都已经完成握手。
  wire store_done =
      (aw_done | lsu_aw_fire) &
      (w_done  | lsu_w_fire);

  always @(posedge clk or posedge rst) begin
    if (rst) begin
      lsu_state <= LSU_IDLE;
      aw_done <= 1'b0;
      w_done <= 1'b0;
    end else if (exception_valid) begin
      lsu_state <= LSU_IDLE;
      aw_done <= 1'b0;
      w_done <= 1'b0;
    end else begin
      case (lsu_state)
        LSU_IDLE: begin
          if (is_load) begin
            aw_done <= 1'b0;
            w_done  <= 1'b0;
            if (lsu_ar_fire)
              lsu_state <= LSU_WAIT_R;
          end else if (is_store) begin
            if (store_done) begin
              aw_done <= 1'b0;
              w_done  <= 1'b0;
              lsu_state <= LSU_WAIT_B;
            end else begin
              aw_done <= aw_done | lsu_aw_fire;
              w_done  <= w_done  | lsu_w_fire;
            end
          end else begin
            aw_done <= 1'b0;
            w_done  <= 1'b0;
          end
        end
        LSU_WAIT_R: begin
          // 收到读数据后，事务完成并直接回到空闲态
          if (lsu_r_fire) begin
            lsu_state <= LSU_IDLE;
          end
        end
        LSU_WAIT_B: begin
          // 收到写响应后，事务完成并直接回到空闲态
          if (lsu_b_fire) begin
            lsu_state <= LSU_IDLE;
          end
        end
        default: begin
          lsu_state <= LSU_IDLE;
          aw_done <= 1'b0;
          w_done <= 1'b0;
        end
      endcase

    end
  end

  // LS 级只能在本条指令完成时被下一条指令替换。
  wire lsu_busy =
      access_valid |
      ((lsu_state == LSU_WAIT_R) & !lsu_r_fire) |
      ((lsu_state == LSU_WAIT_B) & !lsu_b_fire);

  wire ls_to_ex_free = !lsu_busy;
  assign ls_to_ex_stall = !ls_to_ex_free;

  //WB始终可以接收；当前LS指令完成后才能进入WB
  wire ls_to_wb_free = 1'b1;

  // LS指令具备进入WB的条件：EX传来的指令有效、LSU可用且未被冲刷。
  wire ls_can_issue =
      ex_to_ls_valid &&
      ls_to_ex_free &&
      !exception_valid;

  // LSU异常：总线异常
  wire bus_exception_valid =
      load_bad || store_bad;

  //总线异常
  wire [3:0] bus_exception_cause =
      store_bad ? 4'd7 : 4'd5; //cause 5：load访问错误，cause 7：store访问错误

  // LSU异常优先级：EXU异常 > 地址对齐异常 > 总线异常
  wire ls_to_wb_exception_valid =
      ex_to_ls_bits.exception.valid ||
      addr_exception_valid ||
      bus_exception_valid;

  // LSU异常原因：EXU异常 > 地址对齐异常 > 总线异常
  wire [3:0] ls_to_wb_exception_cause =
      ex_to_ls_bits.exception.valid ? ex_to_ls_bits.exception.cause :
      bus_exception_valid            ? bus_exception_cause :
      addr_exception_cause;

  wire ls_to_wb_fire = ls_to_wb_free && ls_can_issue;

  always @(posedge clk or posedge rst) begin
    if (rst) begin
      ls_to_wb_valid <= 1'b0;
    end else if (exception_valid) begin
      ls_to_wb_valid <= 1'b0;
    end else if (ls_to_wb_free) begin
      ls_to_wb_valid <= ls_can_issue;
    end
  end

  // payload 不复位：只有 ls_to_wb_valid=1 时 WB 才会提交。
  always @(posedge clk) begin
    if (!exception_valid && ls_to_wb_free && ls_to_wb_fire) begin
      ls_to_wb_bits.pc             <= ex_to_ls_bits.pc;
      ls_to_wb_bits.inst           <= ex_to_ls_bits.inst;
      ls_to_wb_bits.idu_bundle     <= idu_bundle;
      ls_to_wb_bits.rd             <= ex_to_ls_bits.rd;
      ls_to_wb_bits.rd_data        <= ls_forward_data;
      ls_to_wb_bits.CSR_alu_result <= ex_to_ls_bits.store_or_csr_data;
      ls_to_wb_bits.next_pc        <= ex_to_ls_bits.next_pc;
      ls_to_wb_bits.exception.valid <= ls_to_wb_exception_valid;
      ls_to_wb_bits.exception.cause <= ls_to_wb_exception_cause;
`ifndef YOSYS
      ls_to_wb_bits.alu_result <= ex_to_ls_bits.result;
      ls_to_wb_bits.fetch_cycle <= ex_to_ls_bits.fetch_cycle;
`endif
    end
  end

`ifndef YOSYS
  //仿真观察
  localparam [1:0] LSU_ACCESS_NONE  = 2'd0;
  localparam [1:0] LSU_ACCESS_LOAD  = 2'd1;
  localparam [1:0] LSU_ACCESS_STORE = 2'd2;
  assign MTrace_complete =
      lsu_r_fire ? LSU_ACCESS_LOAD :
      lsu_b_fire ? LSU_ACCESS_STORE :
                   LSU_ACCESS_NONE;
  assign MTrace_wmask = wmask;
  assign MTrace_wdata = store_data;
`ifdef ysyx_25110284_RTL_STATISTICS
  assign STA_lsu_access_type =
      decoded_load  ? LSU_ACCESS_LOAD :
      decoded_store ? LSU_ACCESS_STORE :
                            LSU_ACCESS_NONE;
  assign STA_lsu_complete = MTrace_complete;
  assign STA_lsu_stalled =
      (STA_lsu_access_type != LSU_ACCESS_NONE) && ls_to_ex_stall;
`endif
`endif

endmodule
