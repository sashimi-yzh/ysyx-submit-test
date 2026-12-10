// 定义指令缓存内部查找、缺失、回填和调试通道。
/* verilator lint_off DECLFILENAME */
/* verilator lint_off UNDRIVEN */
/* verilator lint_off UNUSEDSIGNAL */

interface icache_lookup_if
  import icache_pkg::*;
#(
  parameter int unsigned AddrWidth = ICacheAddrWidth,
  parameter int unsigned DataWidth = ICacheDataWidth,
  localparam int unsigned LookupValueW = (AddrWidth > DataWidth) ? AddrWidth : DataWidth
);
  typedef struct packed {
    // 命中时是读数据，缺失时是待回填的地址。
    logic [LookupValueW-1:0] value;
    logic hit;
  } payload_t;

  payload_t payload;
  logic valid;
  logic ready;
  logic fire;

  assign fire = valid && ready;

  modport producer(output payload, valid, input ready, fire);
  modport consumer(input payload, valid, fire, output ready);
  modport monitor(input payload, valid, ready, fire);
endinterface

// 缺失请求与首字响应分别握手，首字可在整行回填结束前返回。
interface icache_miss_if
  import icache_pkg::*;
#(
  parameter int unsigned AddrWidth = ICacheAddrWidth,
  parameter int unsigned DataWidth = ICacheDataWidth
);
  typedef struct packed {logic [AddrWidth-1:0] addr;} req_payload_t;
  typedef struct packed {
    logic [DataWidth-1:0] rdata;
    logic error;
  } rsp_payload_t;

  req_payload_t req_payload;
  logic req_valid;
  logic req_ready;
  logic req_fire;

  rsp_payload_t rsp_payload;
  logic rsp_valid;
  logic rsp_ready;
  logic rsp_fire;

  assign req_fire = req_valid && req_ready;
  assign rsp_fire = rsp_valid && rsp_ready;

  modport master(output req_payload, req_valid, rsp_ready,
      input req_ready, req_fire, rsp_payload, rsp_valid, rsp_fire);
  modport slave(input req_payload, req_valid, req_fire, rsp_ready, rsp_fire,
      output req_ready, rsp_payload, rsp_valid);
  modport monitor(input req_payload, req_valid, req_ready, req_fire,
      rsp_payload, rsp_valid, rsp_ready, rsp_fire);
endinterface

// valid 表示回填事务在途，beat_valid 标记本拍确有回填数据。
interface icache_refill_if
  import icache_pkg::*;
#(
  parameter int unsigned AddrWidth = ICacheAddrWidth,
  parameter int unsigned DataWidth = ICacheDataWidth
);
  typedef struct packed {
    logic [DataWidth-1:0] data;
    logic last;
    logic error;
  } payload_t;

  logic valid;
  logic [AddrWidth-1:0] addr;
  logic beat_valid;
  payload_t payload;

  modport master(output valid, addr, beat_valid, payload);
  modport slave(input valid, addr, beat_valid, payload);
  modport monitor(input valid, addr, beat_valid, payload);
endinterface

`ifndef SYNTHESIS
interface icache_debug_if;
  riscv_bus_pkg::bus_debug_payload_t bus;
  logic lookup_valid;
  logic lookup_fire;
  logic lookup_hit;
  modport producer(output bus, lookup_valid, lookup_fire, lookup_hit);
  modport consumer(input bus, lookup_valid, lookup_fire, lookup_hit);
endinterface
`endif

/* verilator lint_on UNUSEDSIGNAL */
/* verilator lint_on UNDRIVEN */
/* verilator lint_on DECLFILENAME */
