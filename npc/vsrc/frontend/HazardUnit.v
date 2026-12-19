`include "NPC_defines.v"

module ysyx_25110284_HazardUnit (
  input if_to_id_valid,
  input if_to_id_bundle_t if_to_id_bits,
  input inst_decode_bundle_t idu_bundle,

  input id_to_ex_valid,
  input id_to_ex_bundle_t id_to_ex_bits,
  input ex_to_ls_valid,
  input ex_to_ls_bundle_t ex_to_ls_bits,
  input ls_to_wb_valid,
  input ls_to_wb_bundle_t ls_to_wb_bits,

  input [31:0] rf_rs1_data,
  input [31:0] rf_rs2_data,
  input [31:0] ex_forward_data,
  input [31:0] ls_forward_data,
  input ls_forward_ready,
  input [31:0] wb_forward_data,

  output id_hazard,
  output reg [31:0] id_rs1_data,
  output reg [31:0] id_rs2_data
);

  // 当前位于IF/ID的指令。
  wire [3:0] id_rs1_idx = if_to_id_bits.inst[18:15];
  wire [3:0] id_rs2_idx = if_to_id_bits.inst[23:20];
  wire [5:0] id_op = idu_bundle.op;
  wire id_op_uses_rs1 =
      id_op == `ysyx_25110284_OP_LB || id_op == `ysyx_25110284_OP_LH ||
      id_op == `ysyx_25110284_OP_LW || id_op == `ysyx_25110284_OP_LBU ||
      id_op == `ysyx_25110284_OP_LHU || id_op == `ysyx_25110284_OP_SB ||
      id_op == `ysyx_25110284_OP_SH || id_op == `ysyx_25110284_OP_SW ||
      id_op == `ysyx_25110284_OP_ADD || id_op == `ysyx_25110284_OP_SUB ||
      id_op == `ysyx_25110284_OP_SLL || id_op == `ysyx_25110284_OP_SLT ||
      id_op == `ysyx_25110284_OP_SLTU || id_op == `ysyx_25110284_OP_XOR ||
      id_op == `ysyx_25110284_OP_SRL || id_op == `ysyx_25110284_OP_SRA ||
      id_op == `ysyx_25110284_OP_OR || id_op == `ysyx_25110284_OP_AND ||
      id_op == `ysyx_25110284_OP_ADDI || id_op == `ysyx_25110284_OP_SLLI ||
      id_op == `ysyx_25110284_OP_SLTI || id_op == `ysyx_25110284_OP_SLTIU ||
      id_op == `ysyx_25110284_OP_XORI || id_op == `ysyx_25110284_OP_SRLI ||
      id_op == `ysyx_25110284_OP_SRAI || id_op == `ysyx_25110284_OP_ORI ||
      id_op == `ysyx_25110284_OP_ANDI || id_op == `ysyx_25110284_OP_BEQ ||
      id_op == `ysyx_25110284_OP_BNE || id_op == `ysyx_25110284_OP_BLT ||
      id_op == `ysyx_25110284_OP_BGE || id_op == `ysyx_25110284_OP_BLTU ||
      id_op == `ysyx_25110284_OP_BGEU || id_op == `ysyx_25110284_OP_JALR ||
      id_op == `ysyx_25110284_OP_CSRRS || id_op == `ysyx_25110284_OP_CSRRW;
  wire id_op_uses_rs2 =
      id_op == `ysyx_25110284_OP_SB || id_op == `ysyx_25110284_OP_SH ||
      id_op == `ysyx_25110284_OP_SW || id_op == `ysyx_25110284_OP_ADD ||
      id_op == `ysyx_25110284_OP_SUB || id_op == `ysyx_25110284_OP_SLL ||
      id_op == `ysyx_25110284_OP_SLT || id_op == `ysyx_25110284_OP_SLTU ||
      id_op == `ysyx_25110284_OP_XOR || id_op == `ysyx_25110284_OP_SRL ||
      id_op == `ysyx_25110284_OP_SRA || id_op == `ysyx_25110284_OP_OR ||
      id_op == `ysyx_25110284_OP_AND || id_op == `ysyx_25110284_OP_BEQ ||
      id_op == `ysyx_25110284_OP_BNE || id_op == `ysyx_25110284_OP_BLT ||
      id_op == `ysyx_25110284_OP_BGE || id_op == `ysyx_25110284_OP_BLTU ||
      id_op == `ysyx_25110284_OP_BGEU;
  wire id_uses_rs1 =
      id_op_uses_rs1 && (id_rs1_idx != 4'd0);
  wire id_uses_rs2 =
      id_op_uses_rs2 && (id_rs2_idx != 4'd0);

  // 后续各级是否存在会写回寄存器的指令。
  wire [5:0] id_to_ex_op = id_to_ex_bits.idu_bundle.op;
  wire [5:0] ex_to_ls_op = ex_to_ls_bits.idu_bundle.op;
  wire [5:0] ls_to_wb_op = ls_to_wb_bits.idu_bundle.op;
  wire id_to_ex_writes_rd =
      id_to_ex_valid &&
      !id_to_ex_bits.exception.valid &&
      !(id_to_ex_op == `ysyx_25110284_OP_SB || id_to_ex_op == `ysyx_25110284_OP_SH ||
        id_to_ex_op == `ysyx_25110284_OP_SW || id_to_ex_op == `ysyx_25110284_OP_BEQ ||
        id_to_ex_op == `ysyx_25110284_OP_BNE || id_to_ex_op == `ysyx_25110284_OP_BLT ||
        id_to_ex_op == `ysyx_25110284_OP_BGE || id_to_ex_op == `ysyx_25110284_OP_BLTU ||
        id_to_ex_op == `ysyx_25110284_OP_BGEU || id_to_ex_op == `ysyx_25110284_OP_ECALL ||
        id_to_ex_op == `ysyx_25110284_OP_MRET || id_to_ex_op == `ysyx_25110284_OP_FENCE_I ||
        id_to_ex_op == `ysyx_25110284_OP_EBREAK ||
        id_to_ex_op == `ysyx_25110284_OP_INVALID) &&
      (id_to_ex_bits.rd[3:0] != 4'd0);
  wire ex_to_ls_writes_rd =
      ex_to_ls_valid &&
      !ex_to_ls_bits.exception.valid &&
      !(ex_to_ls_op == `ysyx_25110284_OP_SB || ex_to_ls_op == `ysyx_25110284_OP_SH ||
        ex_to_ls_op == `ysyx_25110284_OP_SW || ex_to_ls_op == `ysyx_25110284_OP_BEQ ||
        ex_to_ls_op == `ysyx_25110284_OP_BNE || ex_to_ls_op == `ysyx_25110284_OP_BLT ||
        ex_to_ls_op == `ysyx_25110284_OP_BGE || ex_to_ls_op == `ysyx_25110284_OP_BLTU ||
        ex_to_ls_op == `ysyx_25110284_OP_BGEU || ex_to_ls_op == `ysyx_25110284_OP_ECALL ||
        ex_to_ls_op == `ysyx_25110284_OP_MRET || ex_to_ls_op == `ysyx_25110284_OP_FENCE_I ||
        ex_to_ls_op == `ysyx_25110284_OP_EBREAK ||
        ex_to_ls_op == `ysyx_25110284_OP_INVALID) &&
      (ex_to_ls_bits.rd[3:0] != 4'd0);
  wire ls_to_wb_writes_rd =
      ls_to_wb_valid &&
      !ls_to_wb_bits.exception.valid &&
      !(ls_to_wb_op == `ysyx_25110284_OP_SB || ls_to_wb_op == `ysyx_25110284_OP_SH ||
        ls_to_wb_op == `ysyx_25110284_OP_SW || ls_to_wb_op == `ysyx_25110284_OP_BEQ ||
        ls_to_wb_op == `ysyx_25110284_OP_BNE || ls_to_wb_op == `ysyx_25110284_OP_BLT ||
        ls_to_wb_op == `ysyx_25110284_OP_BGE || ls_to_wb_op == `ysyx_25110284_OP_BLTU ||
        ls_to_wb_op == `ysyx_25110284_OP_BGEU || ls_to_wb_op == `ysyx_25110284_OP_ECALL ||
        ls_to_wb_op == `ysyx_25110284_OP_MRET || ls_to_wb_op == `ysyx_25110284_OP_FENCE_I ||
        ls_to_wb_op == `ysyx_25110284_OP_EBREAK ||
        ls_to_wb_op == `ysyx_25110284_OP_INVALID) &&
      (ls_to_wb_bits.rd[3:0] != 4'd0);

  // 分别检查每一级是否产生当前指令需要的寄存器
  //rs1
  wire ex_rs1_match =
      id_uses_rs1 &&
      id_to_ex_writes_rd &&
      (id_to_ex_bits.rd[3:0] == id_rs1_idx);
  wire ls_rs1_match =
      id_uses_rs1 &&
      ex_to_ls_writes_rd &&
      (ex_to_ls_bits.rd[3:0] == id_rs1_idx);
  wire wb_rs1_match =
      id_uses_rs1 &&
      ls_to_wb_writes_rd &&
      (ls_to_wb_bits.rd[3:0] == id_rs1_idx);

  //rs2
  wire ex_rs2_match =
      id_uses_rs2 &&
      id_to_ex_writes_rd &&
      (id_to_ex_bits.rd[3:0] == id_rs2_idx);
  wire ls_rs2_match =
      id_uses_rs2 &&
      ex_to_ls_writes_rd &&
      (ex_to_ls_bits.rd[3:0] == id_rs2_idx);
  wire wb_rs2_match =
      id_uses_rs2 &&
      ls_to_wb_writes_rd &&
      (ls_to_wb_bits.rd[3:0] == id_rs2_idx);

  // 多条指令同时匹配时必须选择最年轻的生产者
  wire [1:0] rs1_operand_sel =
      ex_rs1_match ? `ysyx_25110284_OPERAND_FROM_EX :
      ls_rs1_match ? `ysyx_25110284_OPERAND_FROM_LS :
      wb_rs1_match ? `ysyx_25110284_OPERAND_FROM_WB :
                     `ysyx_25110284_OPERAND_FROM_REG;
  wire [1:0] rs2_operand_sel =
      ex_rs2_match ? `ysyx_25110284_OPERAND_FROM_EX :
      ls_rs2_match ? `ysyx_25110284_OPERAND_FROM_LS :
      wb_rs2_match ? `ysyx_25110284_OPERAND_FROM_WB :
                     `ysyx_25110284_OPERAND_FROM_REG;

  // 未使用的源寄存器字段可能是立即数的一部分。将这类操作数置零，
  // 避免把未初始化的寄存器值带入 EX，也减少无效翻转。
  always @(*) begin
    case (rs1_operand_sel)
      `ysyx_25110284_OPERAND_FROM_EX: id_rs1_data = ex_forward_data;
      `ysyx_25110284_OPERAND_FROM_LS: id_rs1_data = ls_forward_data;
      `ysyx_25110284_OPERAND_FROM_WB: id_rs1_data = wb_forward_data;
      default: id_rs1_data = id_uses_rs1 ? rf_rs1_data : 32'b0;
    endcase

    case (rs2_operand_sel)
      `ysyx_25110284_OPERAND_FROM_EX: id_rs2_data = ex_forward_data;
      `ysyx_25110284_OPERAND_FROM_LS: id_rs2_data = ls_forward_data;
      `ysyx_25110284_OPERAND_FROM_WB: id_rs2_data = wb_forward_data;
      default: id_rs2_data = id_uses_rs2 ? rf_rs2_data : 32'b0;
    endcase
  end

  //检查每个操作数是否可以被转发
  wire rs1_from_reg_ready =
      (rs1_operand_sel == `ysyx_25110284_OPERAND_FROM_REG);
  wire id_to_ex_is_load =
      id_to_ex_op == `ysyx_25110284_OP_LB || id_to_ex_op == `ysyx_25110284_OP_LH ||
      id_to_ex_op == `ysyx_25110284_OP_LW || id_to_ex_op == `ysyx_25110284_OP_LBU ||
      id_to_ex_op == `ysyx_25110284_OP_LHU;
  wire rs1_from_ex_ready =
      (rs1_operand_sel == `ysyx_25110284_OPERAND_FROM_EX) &&
      !id_to_ex_is_load;
  wire rs1_from_ls_ready =
      (rs1_operand_sel == `ysyx_25110284_OPERAND_FROM_LS) && ls_forward_ready;
  wire rs1_from_wb_ready =
      (rs1_operand_sel == `ysyx_25110284_OPERAND_FROM_WB);
  wire rs1_operand_ready =
      rs1_from_reg_ready ||
      rs1_from_ex_ready ||
      rs1_from_ls_ready ||
      rs1_from_wb_ready;

  wire rs2_from_reg_ready =
      (rs2_operand_sel == `ysyx_25110284_OPERAND_FROM_REG);
  wire rs2_from_ex_ready =
      (rs2_operand_sel == `ysyx_25110284_OPERAND_FROM_EX) &&
      !id_to_ex_is_load;
  wire rs2_from_ls_ready =
      (rs2_operand_sel == `ysyx_25110284_OPERAND_FROM_LS) && ls_forward_ready;
  wire rs2_from_wb_ready =
      (rs2_operand_sel == `ysyx_25110284_OPERAND_FROM_WB);
  wire rs2_operand_ready =
      rs2_from_reg_ready ||
      rs2_from_ex_ready ||
      rs2_from_ls_ready ||
      rs2_from_wb_ready;

  wire data_stall =
      if_to_id_valid && (!rs1_operand_ready || !rs2_operand_ready);

  // CSR指令依赖前面在途CSR指令的执行结果。
  wire id_is_csr =
      id_op == `ysyx_25110284_OP_CSRRS || id_op == `ysyx_25110284_OP_CSRRW ||
      id_op == `ysyx_25110284_OP_ECALL || id_op == `ysyx_25110284_OP_MRET;
  wire id_to_ex_is_csr =
      id_to_ex_op == `ysyx_25110284_OP_CSRRS || id_to_ex_op == `ysyx_25110284_OP_CSRRW ||
      id_to_ex_op == `ysyx_25110284_OP_ECALL || id_to_ex_op == `ysyx_25110284_OP_MRET;
  wire ex_to_ls_is_csr =
      ex_to_ls_op == `ysyx_25110284_OP_CSRRS || ex_to_ls_op == `ysyx_25110284_OP_CSRRW ||
      ex_to_ls_op == `ysyx_25110284_OP_ECALL || ex_to_ls_op == `ysyx_25110284_OP_MRET;
  wire ls_to_wb_is_csr =
      ls_to_wb_op == `ysyx_25110284_OP_CSRRS || ls_to_wb_op == `ysyx_25110284_OP_CSRRW ||
      ls_to_wb_op == `ysyx_25110284_OP_ECALL || ls_to_wb_op == `ysyx_25110284_OP_MRET;
  wire csr_hazard =
      if_to_id_valid && id_is_csr &&
      ((id_to_ex_valid && id_to_ex_is_csr) ||
       (ex_to_ls_valid && ex_to_ls_is_csr) ||
       (ls_to_wb_valid && ls_to_wb_is_csr));

  assign id_hazard = data_stall || csr_hazard;

endmodule
