// 取指级发出读请求，结合顺序取指、分支预测和重定向选择下一条 PC。
module ysyx_25080230_if_stage
  import riscv_bus_pkg::*;
  import riscv_core_pkg::*;
(
  input logic clk_i,
  input logic rst_ni,
  input pc_t boot_pc_i,
  redirect_if.consumer ex_redirect,
  redirect_if.consumer wb_redirect,
  branch_update_if.consumer branch_update,
  output logic imem_flush_o,
  output logic imem_invalidate_o,
  core_bus_if.master imem,
  if_id_if.producer result
`ifndef SYNTHESIS
  , output riscv_debug_pkg::fetch_debug_payload_t debug_o
`endif
);

  pc_t pc_q;
  pc_t sequential_pc, next_pc;
  logic select_wb, select_ex, select_predicted, select_sequential, select_hold;
  typedef struct packed {
    pc_t pc;
    branch_prediction_payload_t prediction;
  } fetch_meta_t;
  fetch_meta_t pending, request_meta;
  branch_predict_if prediction ();
  logic redirect_valid;

  // 指令按四字节对齐，PC 去掉低两位后形成预测表的标签。
  assign prediction.tag = btb_tag_t'(pc_q >> 2);
  ysyx_25080230_branch_predictor u_branch_predictor (
    .clk_i, .rst_ni,
    .invalidate_i(imem_invalidate_o),
    .predict(prediction),
    .update(branch_update)
);

  assign redirect_valid = wb_redirect.valid || ex_redirect.valid;

  // 只有选中的重定向能发出缓存失效请求。
  assign imem_invalidate_o = (select_wb && wb_redirect.payload.imem_invalidate) ||
      (select_ex && ex_redirect.payload.imem_invalidate);

  assign imem.req_valid = rst_ni;
  assign imem.req_payload = '{
      addr: pc_q, write: 1'b0, size: CORE_BUS_SIZE_WORD, wdata: '0
  };

  assign sequential_pc = pc_q + pc_t'(4);

  // 提交级重定向优先于执行级，取指请求握手后才沿预测路径或顺序推进。
  assign select_wb = wb_redirect.valid;
  assign select_ex = !wb_redirect.valid && ex_redirect.valid;
  assign select_predicted = !redirect_valid && imem.req_fire && prediction.payload.taken;
  assign select_sequential = !redirect_valid && imem.req_fire && !prediction.payload.taken;
  assign select_hold = !redirect_valid && !imem.req_fire;
  assign next_pc = ({XLen{select_wb}} & wb_redirect.payload.target_pc) |
      ({XLen{select_ex}} & ex_redirect.payload.target_pc) |
      ({XLen{select_predicted}} & btb_target_pc(pc_q, prediction.payload.target)) |
      ({XLen{select_sequential}} & sequential_pc) |
      ({XLen{select_hold}} & pc_q);

  // 随请求保存 PC 和预测结果，响应到达时再与指令配对。
  assign request_meta = '{pc: pc_q, prediction: prediction.payload};

  ysyx_25080230_stream_register #(
    .T(fetch_meta_t)
) u_fetch_meta (
    .clk_i,
    .rst_ni,
    .flush_i(redirect_valid),
    .valid_i(imem.req_fire && !redirect_valid),
    .ready_o(),
    .data_i(request_meta),
    .valid_o(),
    .ready_i(imem.rsp_fire),
    .data_o(pending)
);

  // 重定向当拍可以接收并丢弃旧响应，避免把它送到译码级。
  assign imem.rsp_ready = redirect_valid || result.ready;
  assign result.valid = imem.rsp_valid && !redirect_valid;

  always_comb begin
    result.payload = '0;
    result.payload.meta.pc = pending.pc;
    result.payload.meta.prediction = pending.prediction;
    result.payload.meta.instr = instr_t'(imem.rsp_payload.rdata);
    // 取指总线错误随指令包传下去，由写回级统一进入异常处理。
    if (imem.rsp_payload.error) begin
      result.payload.exception = '{valid: 1'b1, cause: EXC_INST_ACCESS_FAULT};
    end
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      pc_q <= boot_pc_i;
      imem_flush_o <= 1'b0;
    end else begin
      imem_flush_o <= redirect_valid;
      pc_q <= next_pc;
    end
  end

`ifndef SYNTHESIS
  assign debug_o = '{
    request_fire: imem.req_fire,
    response_fire: imem.rsp_fire,
    request_pc: pc_q,
    result_valid: result.valid,
    instr: result.payload.meta.instr,
    access_fault: imem.rsp_payload.error,
    imem_flush: imem_flush_o,
    bus: '{req_valid: imem.req_valid, req_ready: imem.req_ready,
           rsp_valid: imem.rsp_valid, rsp_ready: imem.rsp_ready}
  };
`endif

endmodule
