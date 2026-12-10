// 集中定义 CoreBus 访问宽度、AXI 事务 ID 和协议常量。
package riscv_bus_pkg;

  typedef enum logic [1:0] {
    CORE_BUS_SIZE_BYTE = 2'd0,
    CORE_BUS_SIZE_HALF = 2'd1,
    CORE_BUS_SIZE_WORD = 2'd2,
    CORE_BUS_SIZE_DWORD = 2'd3
  } core_bus_size_e;

  // 指令缓存与数据端使用不同 ID，共用读通道时可据此分发响应。
  localparam int unsigned ICACHE_AXI_ID = 0;
  localparam int unsigned MEM_AXI_ID = 1;

  // 数据访问采用递增突发编码，缓存整行回填使用回绕编码。
  localparam logic [1:0] AXI4_RESP_OKAY = 2'b00;
  localparam logic [1:0] AXI4_BURST_INCR = 2'b01;
  localparam logic [1:0] AXI4_BURST_WRAP = 2'b10;

`ifndef SYNTHESIS
  typedef struct packed {
    logic req_valid;
    logic req_ready;
    logic rsp_valid;
    logic rsp_ready;
  } bus_debug_payload_t;
`endif

endpackage
