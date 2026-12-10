// 定义流水级握手通道，以及寄存器、CSR、重定向和分支预测接口。
`define RISCV_CORE_STREAM_IF(__name, __payload_t) \
  interface __name; \
    logic valid; \
    logic ready; \
    logic fire; \
    __payload_t payload; \
    assign fire = valid && ready; \
    modport producer(output valid, payload, input ready, fire); \
    modport consumer(input valid, payload, fire, output ready); \
    modport monitor(input valid, ready, fire, payload); \
  endinterface

// 重定向和写回等脉冲只携带有效位，由接收端直接采样，无反压。
`define RISCV_CORE_VALID_IF(__name, __payload_t) \
  interface __name; \
    logic valid; \
    __payload_t payload; \
    modport producer(output valid, payload); \
    modport consumer(input valid, payload); \
    modport monitor(input valid, payload); \
  endinterface

interface gpr_read_if;
  riscv_core_pkg::reg_addr_t rs1_addr;
  riscv_core_pkg::reg_addr_t rs2_addr;
  riscv_core_pkg::word_t rs1_value;
  riscv_core_pkg::word_t rs2_value;
  modport requester(output rs1_addr, rs2_addr, input rs1_value, rs2_value);
  modport responder(input rs1_addr, rs2_addr, output rs1_value, rs2_value);
endinterface

interface csr_read_if;
  riscv_core_pkg::csr_index_e index;
  riscv_core_pkg::word_t data;
  modport requester(output index, input data);
  modport responder(input index, output data);
endinterface

// CSR 提交通道以载荷中的操作码表示空闲或具体的状态变更。
interface csr_commit_if;
  riscv_core_pkg::csr_commit_payload_t payload;
  modport producer(output payload);
  modport consumer(input payload);
endinterface

interface csr_status_if;
  riscv_core_pkg::word_t mtvec;
  riscv_core_pkg::word_t mepc;
  modport producer(output mtvec, mepc);
  modport consumer(input mtvec, mepc);
endinterface

interface branch_predict_if;
  riscv_core_pkg::btb_tag_t tag;
  riscv_core_pkg::branch_prediction_payload_t payload;
  modport requester(output tag, input payload);
  modport responder(input tag, output payload);
  modport monitor(input tag, payload);
endinterface

`RISCV_CORE_VALID_IF(gpr_write_if, riscv_core_pkg::gpr_write_payload_t)

`RISCV_CORE_VALID_IF(redirect_if, riscv_core_pkg::redirect_payload_t)

`RISCV_CORE_VALID_IF(branch_update_if, riscv_core_pkg::branch_update_payload_t)

`RISCV_CORE_STREAM_IF(if_id_if, riscv_core_pkg::if_id_payload_t)
`RISCV_CORE_STREAM_IF(id_ex_if, riscv_core_pkg::id_ex_payload_t)
`RISCV_CORE_STREAM_IF(ex_mem_if, riscv_core_pkg::ex_mem_payload_t)
`RISCV_CORE_STREAM_IF(mem_wb_if, riscv_core_pkg::mem_wb_payload_t)

`undef RISCV_CORE_VALID_IF
`undef RISCV_CORE_STREAM_IF
