// 通用寄存器堆，提供两个读口和一个写口，x0 恒为零。
module ysyx_25080230_regfile
  import riscv_core_pkg::*;
(

  input logic clk_i,

  gpr_read_if.responder gpr_read,
  gpr_write_if.consumer wb
);

  // 对 x0 的读返回常量，物理存储留给其余通用寄存器。
  word_t regs_q[GprCount-1:1];

  always_comb begin
    gpr_read.rs1_value = '0;
    gpr_read.rs2_value = '0;
    for (int i = 1; i < GprCount; i++) begin
      if (gpr_read.rs1_addr == reg_addr_t'(i)) gpr_read.rs1_value |= regs_q[i];
      if (gpr_read.rs2_addr == reg_addr_t'(i)) gpr_read.rs2_value |= regs_q[i];
    end
  end

  // 各寄存器单独译码写使能，共用同一份写回数据。
  for (genvar index = 1; index < GprCount; index++) begin : gen_write
    always_ff @(posedge clk_i) begin
      if (wb.valid && (wb.payload.rd_addr == reg_addr_t'(index))) begin
        regs_q[index] <= wb.payload.wdata;
      end
    end
  end

endmodule
