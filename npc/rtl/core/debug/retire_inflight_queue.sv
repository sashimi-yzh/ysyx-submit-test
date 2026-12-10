// 按流水级的入队和出队握手存放在途指令的调试记录。
`ifndef SYNTHESIS
module ysyx_25080230_retire_inflight_queue
#(
  parameter int unsigned Depth = 1,
  parameter type T = logic
) (

  input logic clk_i,
  input logic rst_ni,
  input logic flush_i,

  input logic in_fire_i,
  input T in_data_i,
  input logic out_fire_i,
  output T out_data_o
);

  ysyx_25080230_stream_fifo #(
    .Depth(Depth),
    .FallThrough(1'b0),
    // 调试队列只跟踪实际握手，允许旧记录离开时在同拍接收新记录。
    .SameCycleRW(1'b1),
    .T(T)
) u_fifo (
    .clk_i,
    .rst_ni,
    .flush_i,
    .usage_o(),
    .data_i(in_data_i),
    .valid_i(in_fire_i),
    .ready_o(),
    .data_o(out_data_o),
    .valid_o(),
    .ready_i(out_fire_i)
);

endmodule
`endif
