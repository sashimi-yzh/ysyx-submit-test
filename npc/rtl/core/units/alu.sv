// 完成整数算术、比较、移位和位运算，并独立输出加法结果。
module ysyx_25080230_alu
  import riscv_core_pkg::*;
(
  input alu_op_e op_i,
  input word_t operand_a_i,
  input word_t operand_b_i,
  output word_t result_o,
  output word_t sum_o
);

  logic subtract, unsigned_less, signed_less;
  logic [XLen+1:0] sum_with_carry;
  word_t adder_b;
  logic shift_left, shift_signed;
  word_t shift_input, shifted, shift_result;

  function automatic word_t reverse_bits(input word_t value);
    for (int i = 0; i < XLen; i++) reverse_bits[i] = value[XLen-1-i];
  endfunction

  // 减法和大小比较共用加法器，低位进位实现补码加一。
  assign subtract = op_i inside {ALU_SUB, ALU_SLT, ALU_SLTU};
  assign adder_b = operand_b_i ^ {XLen{subtract}};
  assign sum_with_carry = {1'b0, operand_a_i, 1'b1} + {1'b0, adder_b, subtract};
  assign sum_o = sum_with_carry[XLen:1];
  // 无符号比较看减法借位，有符号比较在操作数异号时直接看符号。
  assign unsigned_less = !sum_with_carry[XLen+1];
  assign signed_less = (operand_a_i[XLen-1] != operand_b_i[XLen-1]) ?
      operand_a_i[XLen-1] : unsigned_less;

  // 左移前后翻转位序，与右移共用同一移位器。
  assign shift_left = op_i == ALU_SLL;
  assign shift_signed = op_i == ALU_SRA;
  assign shift_input = shift_left ? reverse_bits(operand_a_i) : operand_a_i;
  assign shifted = word_t'($signed({shift_signed && operand_a_i[XLen-1], shift_input})
      >>> operand_b_i[$clog2(XLen)-1:0]);
  assign shift_result = shift_left ? reverse_bits(shifted) : shifted;

  always_comb begin
    result_o = '0;
    if (op_i inside {ALU_ADD, ALU_SUB}) result_o |= sum_o;
    if (op_i inside {ALU_SLL, ALU_SRL, ALU_SRA}) result_o |= shift_result;
    if (op_i == ALU_SLT) result_o[0] |= signed_less;
    if (op_i == ALU_SLTU) result_o[0] |= unsigned_less;
    if (op_i == ALU_XOR) result_o |= operand_a_i ^ operand_b_i;
    if (op_i == ALU_OR) result_o |= operand_a_i | operand_b_i;
    if (op_i == ALU_AND) result_o |= operand_a_i & operand_b_i;
    if (op_i == ALU_PASS_A) result_o |= operand_a_i;
    if (op_i == ALU_PASS_B) result_o |= operand_b_i;
  end

endmodule
