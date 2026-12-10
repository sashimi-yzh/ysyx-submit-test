// 单项直通缓冲。空时组合透传，下游反压时暂存输入。
module ysyx_25080230_fall_through_register #(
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

  assign ready_o = flush_i ? AcceptInputOnFlush : (!valid_q || ready_i);
  assign valid_o = (valid_q || valid_i) && !flush_i;
  // 队列非空时继续输出已存的一项，新输入可在旧项被取走的同拍补位。
  assign data_o = valid_q ? data_q : data_i;

  always_ff @(posedge clk_i) begin
    // 空缓冲中完成直通握手时，无须将该数据再写入寄存器。
    if (rst_ni && valid_i && ready_o && (flush_i || valid_q || !ready_i)) data_q <= data_i;
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) valid_q <= 1'b0;
    else if (flush_i) valid_q <= AcceptInputOnFlush && valid_i;
    else if (ready_o) valid_q <= valid_i && (valid_q || !ready_i);
  end

endmodule
