// 参数化流 FIFO，可选空队列直通与同拍读写。
module ysyx_25080230_stream_fifo #(
  parameter int unsigned Depth = 2,
  parameter bit FallThrough = 1'b0,
  parameter bit SameCycleRW = 1'b0,
  parameter bit AcceptInputOnFlush = 1'b0,
  parameter type T = logic,
  parameter int unsigned PtrW = (Depth > 1) ? $clog2(Depth) : 1,
  parameter int unsigned CountW = (Depth > 1) ? $clog2(Depth + 1) : 1
) (

  input logic clk_i,
  input logic rst_ni,
  input logic flush_i,
  output logic [CountW-1:0] usage_o,

  input T data_i,
  input logic valid_i,
  output logic ready_o,

  output T data_o,
  output logic valid_o,
  input logic ready_i
);

  typedef logic [PtrW-1:0] ptr_t;
  typedef logic [CountW-1:0] count_t;

  T mem_q[Depth];
  ptr_t read_ptr_q;
  ptr_t write_ptr_q;
  count_t count_q;
  logic stored_valid;
  logic push;
  logic pop;
  logic bypass_pop;
  logic store_push;
  logic store_pop;

  // 显式在最后一项回零，以支持深度不是二的整数次幂的队列。
  function automatic ptr_t next_ptr(input ptr_t ptr);
    if (ptr == ptr_t'(Depth - 1)) return '0;
    return ptr + ptr_t'(1);
  endfunction

  assign stored_valid = (count_q != '0);
  assign valid_o = (stored_valid || (FallThrough && valid_i)) && !flush_i;
  assign data_o = (FallThrough && !stored_valid) ? data_i : mem_q[read_ptr_q];
  assign pop = valid_o && ready_i;
  // 允许同拍读写时，满队列可用本拍读出的空位接收新项。
  assign ready_o = flush_i ? AcceptInputOnFlush :
      ((count_q < count_t'(Depth)) || (SameCycleRW && stored_valid && ready_i));
  assign push = valid_i && ready_o;
  assign bypass_pop = FallThrough && !stored_valid && push && pop;

  // 若数据从空队列直通并被接收，读写指针和占用数均不动。
  assign store_push = push && !bypass_pop;
  assign store_pop = pop && stored_valid;
  assign usage_o = count_q;

  always_ff @(posedge clk_i) begin

    if (rst_ni && store_push) mem_q[flush_i ? '0 : write_ptr_q] <= data_i;
  end

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      read_ptr_q <= '0;
      write_ptr_q <= '0;
      count_q <= '0;
    // 若配置允许冲刷同拍接收，接受的新数据成为冲刷后的首项。
    end else if (flush_i) begin
      read_ptr_q <= '0;
      write_ptr_q <= push ? next_ptr('0) : '0;
      count_q <= count_t'(push);
    end else begin
      if (store_pop) read_ptr_q <= next_ptr(read_ptr_q);
      if (store_push) write_ptr_q <= next_ptr(write_ptr_q);
      unique case ({store_push, store_pop})
        2'b10: count_q <= count_q + count_t'(1);
        2'b01: count_q <= count_q - count_t'(1);
        default:;
      endcase
    end
  end

endmodule
