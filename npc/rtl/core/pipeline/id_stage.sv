// 译码级读取源寄存器、生成立即数，并组装执行级载荷。
module ysyx_25080230_id_stage
  import riscv_core_pkg::*;
(

  if_id_if.consumer if_id,
  id_ex_if.producer result,
  output reg_addr_payload_t source_regs_o,
  gpr_read_if.requester gpr_read
`ifndef SYNTHESIS
  , output riscv_debug_pkg::stage_debug_payload_t debug_o
`endif
);

  decode_result_t decoded;
  word_t immediate;

  ysyx_25080230_decoder u_decoder (
    .instr_i(if_id.payload.meta.instr),
    .decode_o(decoded)
);

  ysyx_25080230_imm_gen u_imm_gen (
    .instr_i(if_id.payload.meta.instr),
    .imm_o(immediate)
);

  assign gpr_read.rs1_addr = decoded.reg_addr.rs1_addr;
  assign gpr_read.rs2_addr = decoded.reg_addr.rs2_addr;
  // 旁路单元用实际读取的寄存器编号查找依赖，并可替换读出的值。
  assign source_regs_o = decoded.reg_addr;

  always_comb begin
    result.payload = '0;
    result.payload.pc = if_id.payload.meta.pc;
    result.payload.gpr = decoded.gpr;
    result.payload.prediction = if_id.payload.meta.prediction;
    result.payload.exec_data = '{
      rs1_value: gpr_read.rs1_value, rs2_value: gpr_read.rs2_value, imm: immediate
    };
    result.payload.ctrl = decoded.ctrl;
    result.payload.commit = decoded.commit;

    // 优先保留取指异常。异常载荷借用立即数字段传递地址或非法指令编码。
    if (if_id.payload.exception.valid) begin
      result.payload.exception = if_id.payload.exception;
      result.payload.exec_data.imm = if_id.payload.meta.pc;
    end else if (decoded.illegal) begin
      result.payload.exception = '{valid: 1'b1, cause: EXC_ILLEGAL_INSTR};
      result.payload.exec_data.imm = if_id.payload.meta.instr;
    end else if (decoded.system_op inside {SYS_ECALL, SYS_EBREAK}) begin
      result.payload.exception = '{valid: 1'b1,
          cause: (decoded.system_op == SYS_ECALL) ? EXC_ECALL_M : EXC_BREAKPOINT};
      result.payload.exec_data.imm = '0;
    end

    // 发生异常或目的寄存器为 x0 时，清除通用寄存器写回信息。
    if (result.payload.exception.valid || (decoded.gpr.addr == ZeroReg))
      result.payload.gpr = '0;
  end

  assign if_id.ready = result.ready;
  assign result.valid = if_id.valid;

`ifndef SYNTHESIS
  assign debug_o = '{valid: if_id.valid, ready: if_id.ready};
`endif

endmodule
