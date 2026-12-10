// 按地址掩码把 CoreBus 请求分流到本地设备或默认总线。
module ysyx_25080230_corebus_addr_router
  import riscv_bus_pkg::*;
#(
  parameter int unsigned AddrWidth = 32,
  parameter logic [AddrWidth-1:0] DeviceBase = 32'h0200_0000,
  parameter logic [AddrWidth-1:0] DeviceMask = 32'hffff_0000
) (

  input logic clk_i,
  input logic rst_ni,

  core_bus_if.slave master_bus,
  core_bus_if.master device_bus,
  core_bus_if.master fallback_bus
);

  logic busy_q;
  logic owner_device_q;
  logic request_device;
  logic active_device;

  // 用掩码所选的地址位匹配设备窗口。
  assign request_device = (master_bus.req_payload.addr & DeviceMask) == (DeviceBase & DeviceMask);
  // 请求握手后锁定响应来源，也支持请求和响应同拍完成。
  assign active_device = busy_q ? owner_device_q : request_device;

  assign device_bus.req_payload = master_bus.req_payload;
  assign fallback_bus.req_payload = master_bus.req_payload;
  assign device_bus.req_valid = master_bus.req_valid && !busy_q && request_device;
  assign fallback_bus.req_valid = master_bus.req_valid && !busy_q && !request_device;
  assign master_bus.req_ready = !busy_q &&
      (request_device ? device_bus.req_ready : fallback_bus.req_ready);

  assign device_bus.rsp_ready = master_bus.rsp_ready && active_device;
  assign fallback_bus.rsp_ready = master_bus.rsp_ready && !active_device;
  always_comb begin
    master_bus.rsp_valid = 1'b0;
    master_bus.rsp_payload = '0;
    if (busy_q || master_bus.req_valid) begin
      master_bus.rsp_valid = active_device ? device_bus.rsp_valid : fallback_bus.rsp_valid;
      master_bus.rsp_payload = active_device ? device_bus.rsp_payload : fallback_bus.rsp_payload;
    end
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      busy_q <= 1'b0;
      owner_device_q <= 1'b0;
    end else begin
      // 请求和响应同拍时无需进入忙状态，因为该笔事务已完成。
      if (master_bus.rsp_fire) busy_q <= 1'b0;
      else if (master_bus.req_fire) busy_q <= 1'b1;

      if (master_bus.req_fire) owner_device_q <= request_device;
    end
  end

endmodule
