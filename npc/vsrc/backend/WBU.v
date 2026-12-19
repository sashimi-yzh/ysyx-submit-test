`include "NPC_defines.v"

module ysyx_25110284_WBU (
  input clk,
  input rst,

  //LS输入
  input ls_to_wb_valid,
  input ls_to_wb_bundle_t ls_to_wb_bits,

  //仿真
`ifdef ysyx_25110284_DPI
  input [31:0] ebreak_code,
  input [31:0] mtvec,
`endif

  //写回结果
  output [31:0] write_data,
  output [31:0] CSR_wdata,
  output        write_en,
  output        csr_write_en,

  //WB级提交的精确异常
  output        exception_valid,
  output [3:0]  exception_cause,
  output [31:0] exception_pc
);
`ifdef ysyx_25110284_DPI
  import "DPI-C" function void notify_ebreak(input int ebreak_code, input int pc);
`endif

  wire [5:0] op = ls_to_wb_bits.idu_bundle.op;
  wire writes_rd =
      op == `ysyx_25110284_OP_LB || op == `ysyx_25110284_OP_LH || op == `ysyx_25110284_OP_LW ||
      op == `ysyx_25110284_OP_LBU || op == `ysyx_25110284_OP_LHU ||
      op == `ysyx_25110284_OP_ADD || op == `ysyx_25110284_OP_SUB || op == `ysyx_25110284_OP_SLL ||
      op == `ysyx_25110284_OP_SLT || op == `ysyx_25110284_OP_SLTU || op == `ysyx_25110284_OP_XOR ||
      op == `ysyx_25110284_OP_SRL || op == `ysyx_25110284_OP_SRA || op == `ysyx_25110284_OP_OR ||
      op == `ysyx_25110284_OP_AND || op == `ysyx_25110284_OP_ADDI || op == `ysyx_25110284_OP_SLLI ||
      op == `ysyx_25110284_OP_SLTI || op == `ysyx_25110284_OP_SLTIU ||
      op == `ysyx_25110284_OP_XORI || op == `ysyx_25110284_OP_SRLI ||
      op == `ysyx_25110284_OP_SRAI || op == `ysyx_25110284_OP_ORI ||
      op == `ysyx_25110284_OP_ANDI || op == `ysyx_25110284_OP_LUI ||
      op == `ysyx_25110284_OP_AUIPC || op == `ysyx_25110284_OP_JAL ||
      op == `ysyx_25110284_OP_JALR || op == `ysyx_25110284_OP_CSRRS ||
      op == `ysyx_25110284_OP_CSRRW;

  assign write_data = ls_to_wb_bits.rd_data;

  //WB始终可以接收；LS/WB中存在有效指令时执行写回
  wire wb_free = 1'b1;
  wire wb_can_issue = ls_to_wb_valid;
  wire wb_fire = wb_free && wb_can_issue;

  //确认指令异常
  assign exception_valid =
      wb_fire && ls_to_wb_bits.exception.valid;
  assign exception_cause = ls_to_wb_bits.exception.cause;
  assign exception_pc = ls_to_wb_bits.pc;

  //通用寄存器写使能
  assign write_en = wb_fire && !exception_valid &&
      writes_rd;

  //CSR 写回
  assign CSR_wdata = ls_to_wb_bits.CSR_alu_result;
  assign csr_write_en =
      !exception_valid &&
      (op == `ysyx_25110284_OP_CSRRW ||
       (op == `ysyx_25110284_OP_CSRRS &&
        (ls_to_wb_bits.inst[19:15] != 5'd0)));

`ifdef ysyx_25110284_DPI
  //仿真结束
  always @(posedge clk or posedge rst) begin
    if (!rst && wb_fire && (op == `ysyx_25110284_OP_EBREAK) &&
        (mtvec == 32'b0))
      notify_ebreak(ebreak_code, ls_to_wb_bits.pc);
  end
`endif

endmodule
