`include "NPC_defines.v"

module ysyx_25110284_ALU (
  input id_to_ex_bundle_t id_to_ex_bits,
  input [31:0] CSR_rdata,
  input [31:0] mepc_data,

  output reg [31:0] alu_result,
  output reg [31:0] CSR_alu_result,
  output reg        ex_jump_valid,
  output reg [31:0] ex_jump_target
);

  wire [31:0] pc = id_to_ex_bits.pc;
  wire inst_decode_bundle_t idu_bundle = id_to_ex_bits.idu_bundle;
  wire [5:0] op = idu_bundle.op;
  wire [31:0] rs1_data = id_to_ex_bits.rs1_data;
  wire [31:0] rs2_data = id_to_ex_bits.rs2_data;
  wire is_load =
      op == `ysyx_25110284_OP_LB || op == `ysyx_25110284_OP_LH || op == `ysyx_25110284_OP_LW ||
      op == `ysyx_25110284_OP_LBU || op == `ysyx_25110284_OP_LHU;
  wire is_store =
      op == `ysyx_25110284_OP_SB || op == `ysyx_25110284_OP_SH || op == `ysyx_25110284_OP_SW;

  // 需要立即数参与 ALU 运算的指令共用 imm 作为 B 操作数。
  wire use_imm =
      op == `ysyx_25110284_OP_ADDI || is_load || is_store || op == `ysyx_25110284_OP_JALR ||
      op == `ysyx_25110284_OP_ANDI || op == `ysyx_25110284_OP_XORI ||
      op == `ysyx_25110284_OP_ORI || op == `ysyx_25110284_OP_SLTIU ||
      op == `ysyx_25110284_OP_SLTI || op == `ysyx_25110284_OP_SLLI ||
      op == `ysyx_25110284_OP_SRLI || op == `ysyx_25110284_OP_SRAI;

  wire [31:0] operand_b = use_imm ? idu_bundle.imm : rs2_data;
  wire [4:0] shift_amount = use_imm
                          ? idu_bundle.imm[4:0]
                          : rs2_data[4:0];

  // 共享计算单元。
  wire [31:0] pc_plus4 = pc + 32'd4;
  wire [31:0] pc_imm_target = pc + idu_bundle.imm;
  wire [31:0] add_result = rs1_data + operand_b;
  wire [31:0] sub_result = rs1_data - rs2_data;
  wire [31:0] and_result = rs1_data & operand_b;
  wire [31:0] xor_result = rs1_data ^ operand_b;
  wire [31:0] or_result = rs1_data | operand_b;
  wire [31:0] shift_left_result = rs1_data << shift_amount;
  wire [31:0] shift_right_result = rs1_data >> shift_amount;
  wire [31:0] shift_arith_result = $signed(rs1_data) >>> shift_amount;
  wire [31:0] csr_set_result = rs1_data | CSR_rdata;

  // 比较器也只保留一份，立即数和寄存器形式共用 operand_b。
  wire equal_result = rs1_data == rs2_data;
  wire signed_less = $signed(rs1_data) < $signed(operand_b);
  wire unsigned_less = rs1_data < operand_b;
  wire [31:0] branch_jal_target = pc_imm_target;

  always @(*) begin
    alu_result = 32'h0;
    CSR_alu_result = 32'h0;
    ex_jump_valid = 1'b0;
    ex_jump_target = pc_plus4;

    case (op)
      // ---------------------------------------------------------- 算术 ---
      // add：通用寄存器加法
      `ysyx_25110284_OP_ADD:
        alu_result = add_result;

      // sub：通用寄存器减法
      `ysyx_25110284_OP_SUB:
        alu_result = sub_result;

      // addi：立即数加法
      `ysyx_25110284_OP_ADDI:
        alu_result = add_result;

      // load：计算访存有效地址
      `ysyx_25110284_OP_LB, `ysyx_25110284_OP_LH, `ysyx_25110284_OP_LW,
      `ysyx_25110284_OP_LBU, `ysyx_25110284_OP_LHU:
        alu_result = add_result;

      // store：计算访存有效地址
      `ysyx_25110284_OP_SB, `ysyx_25110284_OP_SH, `ysyx_25110284_OP_SW:
        alu_result = add_result;

      // auipc：当前 PC 加高位立即数
      `ysyx_25110284_OP_AUIPC:
        alu_result = pc_imm_target;

      // lui：将高位立即数写入目标寄存器
      `ysyx_25110284_OP_LUI:
        alu_result = idu_bundle.imm;

      // ---------------------------------------------------------- 逻辑 ---
      // andi：寄存器与立即数按位与
      `ysyx_25110284_OP_ANDI:
        alu_result = and_result;

      // and：两个寄存器按位与
      `ysyx_25110284_OP_AND:
        alu_result = and_result;

      // xori：寄存器与立即数按位异或
      `ysyx_25110284_OP_XORI:
        alu_result = xor_result;

      // xor：两个寄存器按位异或
      `ysyx_25110284_OP_XOR:
        alu_result = xor_result;

      // ori：寄存器与立即数按位或
      `ysyx_25110284_OP_ORI:
        alu_result = or_result;

      // or：两个寄存器按位或
      `ysyx_25110284_OP_OR:
        alu_result = or_result;

      // ------------------------------------------------ 无符号比较 ---
      // sltiu：寄存器与立即数的无符号小于比较
      `ysyx_25110284_OP_SLTIU:
        alu_result = unsigned_less ? 32'd1 : 32'd0;

      // sltu：两个寄存器的无符号小于比较
      `ysyx_25110284_OP_SLTU:
        alu_result = unsigned_less ? 32'd1 : 32'd0;

      // -------------------------------------------------- 有符号比较 ---
      // slt：两个寄存器的有符号小于比较
      `ysyx_25110284_OP_SLT:
        alu_result = signed_less ? 32'd1 : 32'd0;

      // slti：寄存器与立即数的有符号小于比较
      `ysyx_25110284_OP_SLTI:
        alu_result = signed_less ? 32'd1 : 32'd0;

      // ---------------------------------------------------------- 移位 ---
      // sll：寄存器逻辑左移，移位量取 rs2[4:0]
      `ysyx_25110284_OP_SLL:
        alu_result = shift_left_result;

      // slli：立即数逻辑左移，移位量取 imm[4:0]
      `ysyx_25110284_OP_SLLI:
        alu_result = shift_left_result;

      // srl：寄存器逻辑右移，移位量取 rs2[4:0]
      `ysyx_25110284_OP_SRL:
        alu_result = shift_right_result;

      // srli：立即数逻辑右移，移位量取 imm[4:0]
      `ysyx_25110284_OP_SRLI:
        alu_result = shift_right_result;

      // sra：寄存器算术右移，移位量取 rs2[4:0]
      `ysyx_25110284_OP_SRA:
        alu_result = shift_arith_result;

      // srai：立即数算术右移，移位量取 imm[4:0]
      `ysyx_25110284_OP_SRAI:
        alu_result = shift_arith_result;

      // ---------------------------------------------------------- 分支 ---
      // 条件分支共用结果和跳转目标，只根据比较结果决定是否跳转。
      `ysyx_25110284_OP_BEQ, `ysyx_25110284_OP_BNE,
      `ysyx_25110284_OP_BGEU, `ysyx_25110284_OP_BLT,
      `ysyx_25110284_OP_BLTU, `ysyx_25110284_OP_BGE: begin
        case (op)
          `ysyx_25110284_OP_BEQ:  ex_jump_valid = equal_result;
          `ysyx_25110284_OP_BNE:  ex_jump_valid = !equal_result;
          `ysyx_25110284_OP_BGEU: ex_jump_valid = !unsigned_less;
          `ysyx_25110284_OP_BLT:  ex_jump_valid = signed_less;
          `ysyx_25110284_OP_BLTU: ex_jump_valid = unsigned_less;
          `ysyx_25110284_OP_BGE:  ex_jump_valid = !signed_less;
          default:                ex_jump_valid = 1'b0;
        endcase
        alu_result = pc_plus4;
        ex_jump_target = branch_jal_target;
      end

      // ---------------------------------------------------------- 跳转 ---
      // jal：PC 相对立即数跳转
      `ysyx_25110284_OP_JAL: begin
        ex_jump_valid = 1'b1;
        ex_jump_target = branch_jal_target;
        alu_result = branch_jal_target;
      end

      // jalr：寄存器基址加立即数跳转，目标最低位清零
      `ysyx_25110284_OP_JALR: begin
        ex_jump_valid = 1'b1;
        ex_jump_target = add_result & 32'hffff_fffe;
        alu_result = ex_jump_target;
      end

      // ----------------------------------------------------- CSR/系统 ---
      // csrrs：读取 CSR，并按 rs1 置位
      `ysyx_25110284_OP_CSRRS: begin
        alu_result = CSR_rdata;
        CSR_alu_result = csr_set_result;
      end

      // csrrw：读取旧 CSR，并写入 rs1
      `ysyx_25110284_OP_CSRRW: begin
        alu_result = CSR_rdata;
        CSR_alu_result = rs1_data;
      end

      // ecall：环境调用，算术结果置零
      `ysyx_25110284_OP_ECALL:
        alu_result = 32'b0;

      // mret：从机器异常返回，跳转到 mepc
      `ysyx_25110284_OP_MRET: begin
        ex_jump_valid = 1'b1;
        ex_jump_target = mepc_data;
      end

      default: begin
        alu_result = 32'h0;
        CSR_alu_result = 32'h0;
        ex_jump_valid = 1'b0;
        ex_jump_target = pc_plus4;
      end
    endcase
  end

endmodule
