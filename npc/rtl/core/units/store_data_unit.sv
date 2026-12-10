// 将字节或半字复制到各通道，由总线写掩码选择真正写入的位置。
module ysyx_25080230_store_data_unit
  import riscv_core_pkg::*;
(

  input mem_size_e size_i,
  input word_t wdata_i,
  output word_t lane_data_o
);

  logic byte_access, half_access;

  assign byte_access = size_i == MEM_SIZE_BYTE;
  assign half_access = size_i == MEM_SIZE_HALF;
  // 最低字节通道总是直通，其余通道按访问宽度复制子字。
  assign lane_data_o[7:0] = wdata_i[7:0];
  assign lane_data_o[15:8] = byte_access ? wdata_i[7:0] : wdata_i[15:8];
  assign lane_data_o[23:16] = (byte_access || half_access) ? wdata_i[7:0] : wdata_i[23:16];
  assign lane_data_o[31:24] =
      byte_access ? wdata_i[7:0] : (half_access ? wdata_i[15:8] : wdata_i[31:24]);
endmodule
