// 在流水级之间暂存一项数据，通过 ready 传递反压，冲刷时丢弃暂存项。
module ysyx_25080230_stream_register #(
  parameter bit AcceptInputOnFlush = 1'b0,
  parameter type T = logic
) (

  input logic clk_i,
  input logic rst_ni,
  input logic flush_i,

  input logic valid_i,
  output logic ready_o,
  input T data_i,

  output logic valid_o,
  input logic ready_i,
  output T data_o
);

  logic valid_q;
  T data_q;

  // 旧项取走的同一拍可以装入新项，避免额外的空拍。
  assign ready_o = flush_i ? AcceptInputOnFlush : (!valid_q || ready_i);
  assign valid_o = valid_q && !flush_i;
  assign data_o = data_q;

  always_ff @(posedge clk_i) begin
    if (rst_ni && valid_i && ready_o) data_q <= data_i;
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) valid_q <= 1'b0;
    // 冲刷时旧项作废。若允许同时接收，新项下一拍才会输出。
    else if (flush_i) valid_q <= AcceptInputOnFlush && valid_i;
    else if (ready_o) valid_q <= valid_i;
  end

endmodule
