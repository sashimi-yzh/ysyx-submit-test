// 汇集流水各级及 CSR 的观测信号，供退休跟踪和性能计数使用。
/* verilator lint_off DECLFILENAME */
/* verilator lint_off UNDRIVEN */
/* verilator lint_off UNUSEDSIGNAL */

`ifndef SYNTHESIS
interface core_debug_if;
  riscv_debug_pkg::fetch_debug_payload_t fetch;
  riscv_debug_pkg::stage_debug_payload_t decode;
  riscv_debug_pkg::execute_debug_payload_t execute;
  riscv_debug_pkg::memory_debug_payload_t memory;
  riscv_debug_pkg::writeback_debug_payload_t writeback;
  riscv_core_pkg::csr_state_payload_t csr;
  // 消费端只能读取观测信号，调试模块不会反向控制流水线。
  modport consumer(input fetch, decode, execute, memory, writeback, csr);
endinterface
`endif
