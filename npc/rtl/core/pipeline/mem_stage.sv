// 访存级发出数据请求，整理读回数据和总线异常后交给写回级。
module ysyx_25080230_mem_stage
  import riscv_bus_pkg::*;
  import riscv_core_pkg::*;
(

  input logic clk_i,
  input logic rst_ni,

  ex_mem_if.consumer ex_mem,
  core_bus_if.master dmem,
  mem_wb_if.producer result
`ifndef SYNTHESIS
  , output riscv_debug_pkg::memory_debug_payload_t debug_o
`endif
);

  word_t store_lane_data;
  word_t load_result;
  word_t memory_address;
  logic inflight_q;
  logic memory_access;

  function automatic core_bus_size_e to_core_bus_size(input mem_size_e size);
    unique case (size)
      MEM_SIZE_BYTE: return CORE_BUS_SIZE_BYTE;
      MEM_SIZE_HALF: return CORE_BUS_SIZE_HALF;
      MEM_SIZE_WORD: return CORE_BUS_SIZE_WORD;
      default: return CORE_BUS_SIZE_WORD;
    endcase
  endfunction

  // 访存指令复用提交上下文中的值来传递有效地址。
  assign memory_address = ex_mem.payload.commit_ctx.value;

  ysyx_25080230_store_data_unit u_store_data_unit (
    .size_i(ex_mem.payload.mem_req.size),
    .wdata_i(ex_mem.payload.mem_req.wdata),
    .lane_data_o(store_lane_data)
);

  ysyx_25080230_load_data_unit u_load_data_unit (
    .size_i(ex_mem.payload.mem_req.size),
    .sign_ext_i(ex_mem.payload.mem_req.sign_ext),
    .addr_offset_i(memory_address[1:0]),
    .rdata_i(dmem.rsp_payload.rdata),
    .load_data_o(load_result)
);

  assign memory_access = ex_mem.payload.mem_req.valid;

  assign dmem.req_payload.addr = memory_address;
  assign dmem.req_payload.write = ex_mem.payload.mem_req.write;
  assign dmem.req_payload.size = to_core_bus_size(ex_mem.payload.mem_req.size);
  assign dmem.req_payload.wdata = ex_mem.payload.mem_req.write ? store_lane_data : '0;

  // 同一访存只发出一次，请求发出后保持当前指令直到响应被接收。
  assign dmem.req_valid = ex_mem.valid && memory_access && !inflight_q;

  assign dmem.rsp_ready = ex_mem.valid && memory_access && result.ready;

  // 普通指令按结果通道就绪推进，访存则以响应握手为准。
  assign ex_mem.ready = memory_access ? dmem.rsp_fire : result.ready;

  assign result.valid = ex_mem.valid && (!memory_access || dmem.rsp_valid);

  always_comb begin
    result.payload = ex_mem.payload.commit_ctx;
    if (memory_access) begin
      if (dmem.rsp_payload.error) begin

        result.payload.exception = '{valid: 1'b1, cause: ex_mem.payload.mem_req.write ?
            EXC_STORE_ACCESS_FAULT : EXC_LOAD_ACCESS_FAULT};
        result.payload.gpr = '0;
      // 加载响应成功后，将扩展后的读数标为可旁路的结果。
      end else if (!ex_mem.payload.mem_req.write && result.payload.gpr.write) begin
        result.payload.gpr.ready = 1'b1;
        result.payload.value = load_result;
      end
    end
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) inflight_q <= 1'b0;
    else if (dmem.rsp_fire) inflight_q <= 1'b0;
    else if (dmem.req_fire) inflight_q <= 1'b1;
  end

`ifndef SYNTHESIS
  import riscv_debug_pkg::*;

  assign debug_o = '{
    valid: ex_mem.valid, ready: ex_mem.ready,
    mem: '{mem_op: !ex_mem.payload.mem_req.valid ? RETIRE_MEM_NONE :
                       (ex_mem.payload.mem_req.write ? RETIRE_MEM_WRITE : RETIRE_MEM_READ),
           mem_size: ex_mem.payload.mem_req.size,
           mem_addr: memory_address,
           mem_data: ex_mem.payload.mem_req.valid && !ex_mem.payload.mem_req.write ?
                         (result.payload.exception.valid ? '0 : load_result) :
                         ex_mem.payload.mem_req.wdata},
    bus: '{req_valid: dmem.req_valid, req_ready: dmem.req_ready,
           rsp_valid: dmem.rsp_valid, rsp_ready: dmem.rsp_ready}
  };
`endif

endmodule
