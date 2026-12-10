// 将单笔 CoreBus 数据访问转换为单拍 AXI 读写事务。
module ysyx_25080230_mem_axi4
  import riscv_bus_pkg::*;
#(
  parameter int unsigned DataWidth = 32,
  parameter int unsigned IdWidth = 4,
  parameter int unsigned AxiId = MEM_AXI_ID,
  localparam int unsigned StrbWidth = DataWidth / 8
) (

  input logic clk_i,
  input logic rst_ni,

  core_bus_if.slave core_bus,
  axi4_if.master axi
);

  typedef enum logic [2:0] {
    StateIdle,
    StateWriteAddressPending,
    StateWriteDataPending,
    StateReadResponse,
    StateWriteResponse
  } state_e;

  state_e state_q;
  logic read_request;
  logic write_request;
  logic write_address_done;
  logic write_data_done;
  logic write_request_complete;
  logic active_read_response;
  logic active_write_response;
  logic [2:0] axi_size;
  logic [StrbWidth-1:0] write_strb;

  // 根据访问宽度和字内偏移生成 AXI 字节使能。
  function automatic logic [StrbWidth-1:0] wstrb_from_size_addr(
      input core_bus_size_e size, input logic [1:0] addr_offset);
    unique case (size)
      CORE_BUS_SIZE_BYTE: return StrbWidth'(4'b0001 << addr_offset);
      CORE_BUS_SIZE_HALF: return StrbWidth'(4'b0011 << addr_offset);
      default: return '1;
    endcase
  endfunction

  assign axi_size = {1'b0, core_bus.req_payload.size};
  assign write_strb =
      wstrb_from_size_addr(core_bus.req_payload.size, core_bus.req_payload.addr[1:0]);
  assign read_request = (state_q == StateIdle) &&
      core_bus.req_valid && !core_bus.req_payload.write;
  assign write_request = core_bus.req_valid && core_bus.req_payload.write &&
      (state_q inside {StateIdle, StateWriteAddressPending, StateWriteDataPending});

  // AXI 写地址和写数据独立握手，两者都完成才接收上游写请求。
  assign write_address_done = (state_q == StateWriteDataPending) || axi.aw_fire;
  assign write_data_done = (state_q == StateWriteAddressPending) || axi.w_fire;
  assign write_request_complete =
      write_request && write_address_done && write_data_done;

  // 地址握手当拍即可接收响应，无须等待状态机换态。
  assign active_read_response = (state_q == StateReadResponse) || axi.ar_fire;
  assign active_write_response = (state_q == StateWriteResponse) || write_request_complete;

  // 已握手的写通道先撤掉有效信号，等待另一个通道独立完成。
  assign axi.awvalid = write_request && (state_q != StateWriteDataPending);
  assign axi.aw_payload.addr = core_bus.req_payload.addr;
  assign axi.aw_payload.id = IdWidth'(AxiId);
  assign axi.aw_payload.len = 8'd0;
  assign axi.aw_payload.size = axi_size;
  assign axi.aw_payload.burst = AXI4_BURST_INCR;
  assign axi.wvalid = write_request && (state_q != StateWriteAddressPending);
  assign axi.w_payload.data = core_bus.req_payload.wdata;
  assign axi.w_payload.strb = write_strb;
  assign axi.w_payload.last = 1'b1;
  assign axi.bready = active_write_response && core_bus.rsp_ready;
  assign axi.arvalid = read_request;
  assign axi.ar_payload.addr = core_bus.req_payload.addr;
  assign axi.ar_payload.id = IdWidth'(AxiId);
  assign axi.ar_payload.len = 8'd0;
  assign axi.ar_payload.size = axi_size;
  assign axi.ar_payload.burst = AXI4_BURST_INCR;
  assign axi.rready = active_read_response && core_bus.rsp_ready;

  assign core_bus.req_ready = write_request_complete ||
      ((state_q == StateIdle) && !core_bus.req_payload.write && axi.arready);

  always_comb begin
    core_bus.rsp_valid = 1'b0;
    core_bus.rsp_payload = '0;
    // 单拍读额外检查 RLAST 与返回 ID，协议异常和响应码统一上报为总线错误。
    if (active_read_response) begin
      core_bus.rsp_valid = axi.rvalid;
      core_bus.rsp_payload.rdata = axi.r_payload.data;
      core_bus.rsp_payload.error = (axi.r_payload.resp != AXI4_RESP_OKAY) || !axi.r_payload.last ||
          (axi.r_payload.id != IdWidth'(AxiId));
    end else if (active_write_response) begin
      core_bus.rsp_valid = axi.bvalid;
      core_bus.rsp_payload.error = (axi.b_payload.resp != AXI4_RESP_OKAY) ||
          (axi.b_payload.id != IdWidth'(AxiId));
    end
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) state_q <= StateIdle;
    else begin
      unique case (state_q)
        StateIdle, StateWriteAddressPending, StateWriteDataPending: begin
          if (write_request_complete)
            state_q <= core_bus.rsp_fire ? StateIdle : StateWriteResponse;
          else if (axi.aw_fire) state_q <= StateWriteDataPending;
          else if (axi.w_fire) state_q <= StateWriteAddressPending;
          else if (axi.ar_fire)
            state_q <= core_bus.rsp_fire ? StateIdle : StateReadResponse;
        end
        StateReadResponse, StateWriteResponse: begin
          if (core_bus.rsp_fire) state_q <= StateIdle;
        end
        default: state_q <= StateIdle;
      endcase
    end
  end

endmodule
