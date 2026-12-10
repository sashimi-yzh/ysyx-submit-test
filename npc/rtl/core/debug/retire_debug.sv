// 沿流水线追踪指令元数据，在写回握手时输出完整的退休事件。
`ifndef SYNTHESIS
module ysyx_25080230_retire_debug
  import riscv_core_pkg::*;
  import riscv_debug_pkg::*;
#(
  parameter int unsigned ExMaxInflight = 1,
  parameter int unsigned MemMaxInflight = 1
) (
  input logic clk_i,
  input logic rst_ni,
  core_debug_if.consumer debug,
  output pipeline_perf_classes_t classes_o,
  output logic retire_valid_o,
  output retire_debug_payload_t retire_o
);

  typedef struct packed {
    pc_t pc;
    logic [63:0] instid;
  } fetch_meta_t;

  typedef struct packed {
    instruction_debug_payload_t meta;
    perf_class_e perf_class;
  } instruction_trace_t;

  typedef struct packed {
    instruction_trace_t instruction;
    retire_redirect_payload_t redirect;
  } ex_trace_t;

  typedef struct packed {
    ex_trace_t executed;
    retire_mem_payload_t mem;
  } mem_trace_t;

  logic [63:0] instid_q;
  fetch_meta_t fetch_meta;
  instruction_trace_t fetched, executing;
  ex_trace_t executed;
  mem_trace_t completed;
  retire_debug_payload_t retired;
  logic decode_fire, execute_fire, memory_fire, writeback_fire;
  logic redirect;

  assign redirect = debug.execute.redirect || debug.writeback.redirect.valid;

  assign decode_fire = debug.decode.valid && debug.decode.ready;
  assign execute_fire = debug.execute.valid && debug.execute.ready;
  assign memory_fire = debug.memory.valid && debug.memory.ready;
  assign writeback_fire = debug.writeback.valid && debug.writeback.ready;

  always_ff @(posedge clk_i) begin
    if (!rst_ni) instid_q <= 64'd1;
    // 编号在取指请求时分配，被冲刷的指令可能在退休序列中留下编号空档。
    else if (debug.fetch.request_fire) instid_q <= instid_q + 64'd1;
  end

  ysyx_25080230_stream_register #(
    .T(fetch_meta_t)
) u_fetch_meta (
    .clk_i,
    .rst_ni,
    .flush_i(redirect),
    .valid_i(debug.fetch.request_fire && !redirect),
    .ready_o(),
    .data_i('{pc: debug.fetch.request_pc, instid: instid_q}),
    .valid_o(),
    .ready_i(debug.fetch.response_fire),
    .data_o(fetch_meta)
);

  // 用请求阶段保存的 PC 和流水编号关联返回的指令。
  assign fetched = '{
    meta: '{pc: fetch_meta.pc, instr: debug.fetch.instr, instid: fetch_meta.instid},
    perf_class: classify_opcode(debug.fetch.instr[6:0], debug.fetch.access_fault)
  };

  ysyx_25080230_retire_inflight_queue #(
    // 译码到执行的记录随对应流水级推进，写回重定向时同步冲刷。
    .T(instruction_trace_t)
) u_id_ex_trace (
    .clk_i,
    .rst_ni,
    .flush_i(debug.writeback.redirect.valid),
    .in_fire_i(decode_fire),
    .in_data_i(fetched),
    .out_fire_i(execute_fire),
    .out_data_o(executing)
);

  ysyx_25080230_retire_inflight_queue #(
    .Depth(ExMaxInflight),
    .T(ex_trace_t)
) u_ex_mem_trace (
    .clk_i,
    .rst_ni,
    .flush_i(debug.writeback.redirect.valid),
    .in_fire_i(execute_fire),
    .in_data_i('{instruction: executing, redirect: debug.execute.branch}),
    .out_fire_i(memory_fire),
    .out_data_o(executed)
);

  ysyx_25080230_retire_inflight_queue #(
    // 完成访存的指令记录仍需交付写回，因此这一级队列不接收冲刷。
    .Depth(MemMaxInflight),
    .T(mem_trace_t)
) u_mem_wb_trace (
    .clk_i,
    .rst_ni,

    .flush_i(1'b0),
    .in_fire_i(memory_fire),
    .in_data_i('{executed: executed, mem: debug.memory.mem}),
    .out_fire_i(writeback_fire),
    .out_data_o(completed)
);

  assign classes_o = '{
    id_class: fetched.perf_class,
    ex_class: executing.perf_class,
    mem_class: executed.instruction.perf_class,
    wb_class: completed.executed.instruction.perf_class
  };

  // 汇合流水各级的记录。写回级重定向优先于执行级分支结果。
  always_comb begin
    retired = '0;
    retired.meta = completed.executed.instruction.meta;
    retired.gpr_we = debug.writeback.gpr_we;
    retired.gpr_waddr = debug.writeback.gpr_waddr;
    retired.gpr_wdata = debug.writeback.gpr_wdata;
    retired.mem = completed.mem;
    retired.redirect = completed.executed.redirect;
    retired.csr = debug.csr;
    // 异常在写回握手时提交，异常标记随该条退休记录一起采样。
    retired.trap_taken = writeback_fire && (debug.writeback.kind == COMMIT_TRAP);
    if (writeback_fire && (retired.trap_taken || (debug.writeback.kind == COMMIT_MRET)))
      // 异常和 MRET 的退休记录忽略访存观测值。
      retired.mem.mem_op = RETIRE_MEM_NONE;
    if (writeback_fire && debug.writeback.redirect.valid)
      retired.redirect = debug.writeback.redirect;
  end

  assign retire_valid_o = writeback_fire;
  assign retire_o = retired;

endmodule
`endif
