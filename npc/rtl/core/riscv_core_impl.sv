// 连接五级流水线、数据旁路、架构状态和调试模块。
module ysyx_25080230_riscv_core_impl
  import riscv_bus_pkg::*;
  import riscv_core_pkg::*;
(

  input logic clk_i,

  input logic rst_ni,
  input pc_t boot_pc_i,

  core_bus_if imem,
  core_bus_if dmem,

  output logic imem_flush_o,
  output logic imem_invalidate_o,

  output logic imem_miss_allowed_o
`ifndef SYNTHESIS
  , output logic debug_retire_valid_o,
  output riscv_debug_pkg::retire_debug_payload_t debug_retire_o,
  output riscv_debug_pkg::performance_debug_payload_t performance_o
`endif
);

  if_id_if fetch_result ();
  reg_addr_payload_t decoded_sources;
  id_ex_if decode_result ();
  id_ex_if id_ex ();
  ex_mem_if execute_result ();
  ex_mem_if ex_mem ();
  ex_mem_if memory_input ();
  mem_wb_if memory_result ();
  mem_wb_if mem_wb ();

  redirect_if ex_redirect ();
  redirect_if wb_redirect ();
  branch_update_if branch_update ();
  csr_read_if csr_read ();
  csr_commit_if csr_commit ();
  csr_status_if csr_status ();
  gpr_read_if gpr_read ();
  id_ex_if forwarded ();
  gpr_write_if wb ();

  // 执行级仍有可能重定向时，限制取指缓存发起缺失请求。
  assign imem_miss_allowed_o = rst_ni && (!id_ex.valid ||
      ((id_ex.payload.ctrl.branch_op == BR_NONE) && !id_ex.payload.prediction.taken));

  ysyx_25080230_if_stage u_if_stage (
    .clk_i,
    .rst_ni,
    .boot_pc_i,
    .ex_redirect,
    .wb_redirect,
    .branch_update,
    .imem_flush_o,
    .imem_invalidate_o,
    .imem,
    .result(fetch_result)
`ifndef SYNTHESIS
    , .debug_o(gen_debug.bus.fetch)
`endif
);

  ysyx_25080230_id_stage u_id_stage (
    .if_id(fetch_result),
    .result(decode_result),
    .source_regs_o(decoded_sources),
    .gpr_read
`ifndef SYNTHESIS
    , .debug_o(gen_debug.bus.decode)
`endif
);

  ysyx_25080230_forwarding_unit u_forwarding_unit (
    .source_regs_i(decoded_sources),
    .decoded(decode_result),
    .id_ex(id_ex),
    .ex_result(execute_result),
    .ex_mem(ex_mem),
    .mem_result(memory_result),
    .wb,
    .result(forwarded)
);

  ysyx_25080230_stream_register #(
    // 译码后的指令先经过旁路，再写入可被写回重定向冲刷的级间寄存器。
    .T(id_ex_payload_t)
) u_id_ex_register (
    .clk_i,
    .rst_ni,
    .flush_i(wb_redirect.valid),
    .valid_i(forwarded.valid),
    .ready_o(forwarded.ready),
    .data_i(forwarded.payload),
    .valid_o(id_ex.valid),
    .ready_i(id_ex.ready),
    .data_o(id_ex.payload)
);

  ysyx_25080230_ex_stage u_ex_stage (
    .id_ex(id_ex),
    .redirect(ex_redirect),
    .branch_update,
    .result(execute_result)
`ifndef SYNTHESIS
    , .debug_o(gen_debug.bus.execute)
`endif
);

  ysyx_25080230_stream_register #(
    // 执行结果跨拍进入访存级，写回重定向会丢弃这批在途指令。
    .T(ex_mem_payload_t)
) u_ex_mem_register (
    .clk_i,
    .rst_ni,
    .flush_i(wb_redirect.valid),
    .valid_i(execute_result.valid),
    .ready_o(execute_result.ready),
    .data_i(execute_result.payload),
    .valid_o(ex_mem.valid),
    .ready_i(ex_mem.ready),
    .data_o(ex_mem.payload)
);

  // 写回重定向时屏蔽年轻指令的访存请求。
  assign memory_input.payload = ex_mem.payload;
  assign memory_input.valid = ex_mem.valid && !wb_redirect.valid;
  assign ex_mem.ready = memory_input.ready && !wb_redirect.valid;

  ysyx_25080230_mem_stage u_mem_stage (
    .clk_i,
    .rst_ni,
    .ex_mem(memory_input),
    .dmem,
    .result(memory_result)
`ifndef SYNTHESIS
    , .debug_o(gen_debug.bus.memory)
`endif
);

  always_ff @(posedge clk_i) begin
    mem_wb.payload <= memory_result.payload;
    mem_wb.valid <= rst_ni && memory_result.valid;
  end
  // 写回始终能接收结果，访存级的反压只来自数据总线事务。
  assign memory_result.ready = 1'b1;

  ysyx_25080230_wb_stage u_wb_stage (
    .mem_wb(mem_wb),
    .csr_read,
    .csr_commit,
    .csr_status,
    .redirect(wb_redirect),
    .wb
`ifndef SYNTHESIS
    , .debug_o(gen_debug.bus.writeback)
`endif
);

  ysyx_25080230_regfile u_regfile (
    .clk_i,
    .gpr_read,
    .wb
);

  ysyx_25080230_csr_unit u_csr_unit (
    .clk_i,
    .rst_ni,
    .csr_read,
    .commit(csr_commit),
    .status(csr_status)
`ifndef SYNTHESIS
    , .debug_o(gen_debug.bus.csr)
`endif
);

`ifndef SYNTHESIS
  generate
    begin : gen_debug
      import riscv_debug_pkg::*;

      core_debug_if bus ();
      pipeline_perf_classes_t debug_classes;

      ysyx_25080230_retire_debug u_retire_debug (
        .clk_i,
        .rst_ni,
        .debug(bus),
        .classes_o(debug_classes),
        .retire_valid_o(debug_retire_valid_o),
        .retire_o(debug_retire_o)
);

      ysyx_25080230_performance_stats u_performance_stats (
        .clk_i,
        .rst_ni,
        .debug(bus),
        .classes_i(debug_classes),
        .performance_o
);
    end
  endgenerate
`endif

endmodule
