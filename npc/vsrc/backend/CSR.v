`include "NPC_defines.v"

module ysyx_25110284_CSR (
  input clk,
  input rst,

  //EX 级读取 CSR
  input        id_to_ex_valid,
  input [11:0] id_to_ex_addr,
  output reg [31:0] rdata,

  //WB 级提交 CSR 写入和异常状态
  input        ls_to_wb_valid,
  input [11:0] ls_to_wb_addr,
  input        csr_write_en,
  input [31:0] ls_to_wb_wdata,
  input inst_decode_bundle_t ls_to_wb_bundle,

  //WB提交的精确异常
  input        csr_exception_en,
  input [3:0]  exception_cause,
  input [31:0] exception_pc,

  output [31:0] mtvec_data,
  output [31:0] mepc_data,
  output [63:0] mtime
);

  //CSR 状态
  reg        mstatus_mie;
  reg        mstatus_mpie;
  reg [29:0] mtvec_base;
  reg [29:0] mepc_base;
  reg  [3:0] mcause_code;
  reg [63:0] mcycle_counter;
  wire [31:0] mstatus = {
      19'b0, 2'b11, 3'b0, mstatus_mpie, 3'b0, mstatus_mie, 3'b0
  };
  wire [31:0] mcause = {28'b0, mcause_code};
  wire [31:0] mtvec = {mtvec_base, 2'b00};
  wire [31:0] mepc  = {mepc_base,  2'b00};
  wire [31:0] mvendorid = 32'h79737978;
  wire [31:0] marchid   = 32'h17F270C;
  wire csr_commit = ls_to_wb_valid && csr_write_en;

  // CLINT 与 CSR 共用计数器。写 mcycle/mcycleh 也会改变 MMIO 读到的时间。
  assign mtime = mcycle_counter;

  //异常和普通 CSR 写入
  always @(posedge clk or posedge rst) begin
    if (rst) begin
      mstatus_mie   <= 1'b0;
      mstatus_mpie  <= 1'b0;
      mtvec_base  <= 30'b0;
      mepc_base   <= 30'b0;
      mcause_code <= 4'b0;
      mcycle_counter <= 64'b0;
    end else if (csr_exception_en) begin
      mcycle_counter <= mcycle_counter + 64'd1;
      mepc_base <= exception_pc[31:2];
      mcause_code <= exception_cause;
      mstatus_mpie <= mstatus_mie;
      mstatus_mie  <= 1'b0;
    end else if (ls_to_wb_valid &&
                 (ls_to_wb_bundle.op == `ysyx_25110284_OP_MRET)) begin
      mcycle_counter <= mcycle_counter + 64'd1;
      mstatus_mie  <= mstatus_mpie;
      mstatus_mpie <= 1'b1;
    end else if (csr_commit) begin
      mcycle_counter <= mcycle_counter + 64'd1;
      case (ls_to_wb_addr)
        12'h300: begin
          mstatus_mie  <= ls_to_wb_wdata[3];
          mstatus_mpie <= ls_to_wb_wdata[7];
        end
        12'h305: mtvec_base <= ls_to_wb_wdata[31:2];
        12'h341: mepc_base  <= ls_to_wb_wdata[31:2];
        12'h342: mcause_code <= ls_to_wb_wdata[3:0];
        12'hB00: mcycle_counter[31:0]  <= ls_to_wb_wdata;
        12'hB80: mcycle_counter[63:32] <= ls_to_wb_wdata;
        default: ;
      endcase
    end else begin
      mcycle_counter <= mcycle_counter + 64'd1;
    end
  end

  //CSR 读取
  always @(*) begin
    rdata = 32'b0;
    if (id_to_ex_valid) begin
      case (id_to_ex_addr)
        12'hF11: rdata = mvendorid;
        12'hF12: rdata = marchid;
        12'h300: rdata = mstatus;
        12'h305: rdata = mtvec;
        12'h341: rdata = mepc;
        12'h342: rdata = mcause;
        12'hB00: rdata = mcycle_counter[31:0];
        12'hB80: rdata = mcycle_counter[63:32];
        default: rdata = 32'b0;
      endcase
    end
  end

  //异常和返回入口
  assign mtvec_data = mtvec;
  assign mepc_data = mepc;

endmodule
