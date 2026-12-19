`include "NPC_defines.v"

module ysyx_25110284_Decoder (
  input [31:0] inst,
  output inst_decode_bundle_t idu_bundle
);

  wire [6:0] opcode = inst[6:0];
  wire [2:0] funct3 = inst[14:12];
  wire       funct7_5 = inst[30];

  // I 型：ADDI、SLTI、SLTIU、XORI、ORI、ANDI、SLLI、SRLI、SRAI
  //        LB、LH、LW、LBU、LHU、JALR
  wire [11:0] imm_i = inst[31:20];

  // S 型：SB、SH、SW
  wire [11:0] imm_s = {inst[31:25], inst[11:7]};

  // U 型：LUI、AUIPC
  wire [19:0] imm_u = inst[31:12];

  // J 型：JAL
  wire [19:0] imm_j = {inst[31], inst[19:12], inst[20], inst[30:21]};

  // B 型：BEQ、BNE、BLT、BGE、BLTU、BGEU
  wire [12:0] imm_b = {inst[31], inst[7], inst[30:25], inst[11:8], 1'b0};

  reg [5:0] op;

  always @(*) begin
    op = `ysyx_25110284_OP_INVALID;

    case (opcode)
      // 寄存器-寄存器运算
      7'b0110011: begin
        case (funct3)
          3'b000: op = funct7_5 ? `ysyx_25110284_OP_SUB  : `ysyx_25110284_OP_ADD;
          3'b001: op = `ysyx_25110284_OP_SLL;
          3'b010: op = `ysyx_25110284_OP_SLT;
          3'b011: op = `ysyx_25110284_OP_SLTU;
          3'b100: op = `ysyx_25110284_OP_XOR;
          3'b101: op = funct7_5 ? `ysyx_25110284_OP_SRA  : `ysyx_25110284_OP_SRL;
          3'b110: op = `ysyx_25110284_OP_OR;
          3'b111: op = `ysyx_25110284_OP_AND;
          default: ;
        endcase
      end

      // 寄存器-立即数运算
      7'b0010011: begin
        case (funct3)
          3'b000: op = `ysyx_25110284_OP_ADDI;
          3'b001: op = `ysyx_25110284_OP_SLLI;
          3'b010: op = `ysyx_25110284_OP_SLTI;
          3'b011: op = `ysyx_25110284_OP_SLTIU;
          3'b100: op = `ysyx_25110284_OP_XORI;
          3'b101: op = funct7_5 ? `ysyx_25110284_OP_SRAI : `ysyx_25110284_OP_SRLI;
          3'b110: op = `ysyx_25110284_OP_ORI;
          3'b111: op = `ysyx_25110284_OP_ANDI;
          default: ;
        endcase
      end

      // Load
      7'b0000011: begin
        case (funct3)
          3'b000: op = `ysyx_25110284_OP_LB;
          3'b001: op = `ysyx_25110284_OP_LH;
          3'b010: op = `ysyx_25110284_OP_LW;
          3'b100: op = `ysyx_25110284_OP_LBU;
          3'b101: op = `ysyx_25110284_OP_LHU;
          default: ;
        endcase
      end

      // Store
      7'b0100011: begin
        case (funct3)
          3'b000: op = `ysyx_25110284_OP_SB;
          3'b001: op = `ysyx_25110284_OP_SH;
          3'b010: op = `ysyx_25110284_OP_SW;
          default: ;
        endcase
      end

      // Branch
      7'b1100011: begin
        case (funct3)
          3'b000: op = `ysyx_25110284_OP_BEQ;
          3'b001: op = `ysyx_25110284_OP_BNE;
          3'b100: op = `ysyx_25110284_OP_BLT;
          3'b101: op = `ysyx_25110284_OP_BGE;
          3'b110: op = `ysyx_25110284_OP_BLTU;
          3'b111: op = `ysyx_25110284_OP_BGEU;
          default: ;
        endcase
      end

      // U/J 型
      7'b0110111: op = `ysyx_25110284_OP_LUI;
      7'b0010111: op = `ysyx_25110284_OP_AUIPC;
      7'b1101111: op = `ysyx_25110284_OP_JAL;

      7'b1100111:
        if (funct3 == 3'b000)
          op = `ysyx_25110284_OP_JALR;

      // CSR 和系统指令
      7'b1110011: begin
        case (funct3)
          3'b001: op = `ysyx_25110284_OP_CSRRW;
          3'b010: op = `ysyx_25110284_OP_CSRRS;
          3'b000:
            if (inst == 32'h0000_0073)
              op = `ysyx_25110284_OP_ECALL;
            else if (inst == 32'h0010_0073)
              op = `ysyx_25110284_OP_EBREAK;
            else if (inst == 32'h3020_0073)
              op = `ysyx_25110284_OP_MRET;
          default: ;
        endcase
      end

      7'b0001111:
        if (inst == 32'h0000_100f)
          op = `ysyx_25110284_OP_FENCE_I;

      default: ;
    endcase
  end

  // 立即数格式由 opcode 决定。
  wire [31:0] imm =
      // J 型：JAL，最低位补 0 后符号扩展
      opcode == 7'b1101111 ? {{11{imm_j[19]}}, imm_j, 1'b0} :
      // B 型：BEQ、BNE、BLT、BGE、BLTU、BGEU，最低位已补 0，直接符号扩展
      opcode == 7'b1100011 ? {{19{imm_b[12]}}, imm_b} :
      // S 型：SB、SH、SW，12 位偏移量符号扩展
      opcode == 7'b0100011 ? {{20{imm_s[11]}}, imm_s} :
      // U 型：LUI、AUIPC，低 12 位补 0
      (opcode == 7'b0110111 || opcode == 7'b0010111) ? {imm_u, 12'b0} :
      // I 型：ADDI、SLTI、SLTIU、XORI、ORI、ANDI、SLLI、SRLI、SRAI、
      //       LB、LH、LW、LBU、LHU、JALR，符号扩展 inst[31:20]，移位量取低 5 位
      // SYSTEM：CSRRW、CSRRS、ECALL、EBREAK、MRET 共用该分支，CSR 地址取低 12 位
      (opcode == 7'b0010011 || opcode == 7'b0000011 ||
       opcode == 7'b1100111 || opcode == 7'b1110011)
          ? {{20{imm_i[11]}}, imm_i} :
            32'b0;  // 其他 opcode 的立即数置零

  assign idu_bundle.imm = imm;
  assign idu_bundle.op = op;
  assign idu_bundle.illegal_inst = (op == `ysyx_25110284_OP_INVALID);

endmodule
