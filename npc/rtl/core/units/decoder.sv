// 将指令编码翻译为寄存器索引、流水线控制和提交操作。
module ysyx_25080230_decoder
  import riscv_core_pkg::*;
(
  input instr_t instr_i,
  output decode_result_t decode_o
);

  opcode_e opcode;
  funct3_t funct3;
  funct7_t funct7;

  assign opcode = opcode_e'(instr_i[6:0]);
  assign funct3 = instr_i[14:12];
  assign funct7 = instr_i[31:25];

  always_comb begin
    decode_o = '0;
    decode_o.reg_addr.rs1_addr = instr_i[19:15];
    decode_o.reg_addr.rs2_addr = instr_i[24:20];
    decode_o.gpr.addr = instr_i[11:7];
    decode_o.ctrl.mem_size = MEM_SIZE_WORD;

    decode_o.illegal = 1'b1;

    // 默认视编码为非法，仅在识别到支持的操作和子编码后清除标记。
    case (opcode)
      OPC_LUI: begin
        decode_o.ctrl.op_b_sel = OP_B_IMM;
        decode_o.ctrl.alu_op = ALU_PASS_B;
        decode_o.gpr.write = 1'b1;
        decode_o.illegal = 1'b0;
      end

      OPC_AUIPC: begin
        decode_o.ctrl.op_a_is_pc = 1'b1;
        decode_o.ctrl.op_b_sel = OP_B_IMM;
        decode_o.gpr.write = 1'b1;
        decode_o.illegal = 1'b0;
      end

      OPC_JAL: begin
        decode_o.ctrl.op_a_is_pc = 1'b1;
        decode_o.ctrl.op_b_sel = OP_B_IMM;
        decode_o.ctrl.link_pc4 = 1'b1;
        decode_o.ctrl.branch_op = BR_JAL;
        decode_o.gpr.write = 1'b1;
        decode_o.illegal = 1'b0;
      end

      OPC_JALR: begin
        decode_o.ctrl.op_b_sel = OP_B_IMM;
        decode_o.ctrl.link_pc4 = 1'b1;
        decode_o.ctrl.branch_op = BR_JALR;
        decode_o.gpr.write = 1'b1;
        decode_o.illegal = (funct3 != 3'b000);
      end

      OPC_BRANCH: begin

        decode_o.ctrl.op_a_is_pc = 1'b1;
        decode_o.ctrl.op_b_sel = OP_B_IMM;
        case (funct3)
          3'b000: decode_o.ctrl.branch_op = BR_BEQ;
          3'b001: decode_o.ctrl.branch_op = BR_BNE;
          3'b100: decode_o.ctrl.branch_op = BR_BLT;
          3'b101: decode_o.ctrl.branch_op = BR_BGE;
          3'b110: decode_o.ctrl.branch_op = BR_BLTU;
          3'b111: decode_o.ctrl.branch_op = BR_BGEU;
          default:;
        endcase
        decode_o.illegal = (decode_o.ctrl.branch_op == BR_NONE);
      end

      OPC_LOAD: begin
        decode_o.ctrl.op_b_sel = OP_B_IMM;
        decode_o.ctrl.mem_cmd = MEM_LOAD;
        decode_o.ctrl.mem_sign_ext = !funct3[2];
        decode_o.gpr.write = 1'b1;
        case (funct3)
          3'b000, 3'b100: decode_o.ctrl.mem_size = MEM_SIZE_BYTE;
          3'b001, 3'b101: decode_o.ctrl.mem_size = MEM_SIZE_HALF;
          3'b010: decode_o.ctrl.mem_size = MEM_SIZE_WORD;
          default: decode_o.ctrl.mem_cmd = MEM_NONE;
        endcase
        decode_o.illegal = (decode_o.ctrl.mem_cmd == MEM_NONE);
      end

      OPC_STORE: begin
        decode_o.ctrl.op_b_sel = OP_B_IMM;
        decode_o.ctrl.mem_cmd = MEM_STORE;
        case (funct3)
          3'b000: decode_o.ctrl.mem_size = MEM_SIZE_BYTE;
          3'b001: decode_o.ctrl.mem_size = MEM_SIZE_HALF;
          3'b010: decode_o.ctrl.mem_size = MEM_SIZE_WORD;
          default: decode_o.ctrl.mem_cmd = MEM_NONE;
        endcase
        decode_o.illegal = (decode_o.ctrl.mem_cmd == MEM_NONE);
      end

      OPC_OP, OPC_OP_IMM: begin
        decode_o.gpr.write = 1'b1;
        decode_o.ctrl.op_b_sel = (opcode == OPC_OP_IMM) ? OP_B_IMM : OP_B_RS2;

        // 多数算术操作可直接用 funct3 映射，SUB 和 SRA 根据指令的位 30 区分。
        decode_o.ctrl.alu_op = alu_op_e'({1'b0, funct3});
        if ((opcode == OPC_OP) && (funct3 == 3'b000) && instr_i[30])
          decode_o.ctrl.alu_op = ALU_SUB;
        if ((funct3 == 3'b101) && instr_i[30]) decode_o.ctrl.alu_op = ALU_SRA;
        if (opcode == OPC_OP)
          decode_o.illegal = (funct7 != 7'b0000000) &&
              !((funct7 == 7'b0100000) && (funct3 inside {3'b000, 3'b101}));
        else if (funct3 == 3'b001)
          decode_o.illegal = (funct7 != 7'b0000000);
        else if (funct3 == 3'b101)
          decode_o.illegal = !(funct7 inside {7'b0000000, 7'b0100000});
        else decode_o.illegal = 1'b0;
      end

      OPC_MISC_MEM: begin
        case (funct3)
          3'b000: decode_o.illegal = 1'b0;
          3'b001: begin
            decode_o.commit.fence_i = 1'b1;
            decode_o.illegal = 1'b0;
          end
          default:;
        endcase
      end

      OPC_SYSTEM: begin
        if (funct3 == 3'b000) begin
          case (instr_i)
            32'h0000_0073: begin
              decode_o.system_op = SYS_ECALL;
              decode_o.illegal = 1'b0;
            end
            32'h0010_0073: begin
              decode_o.system_op = SYS_EBREAK;
              decode_o.illegal = 1'b0;
            end
            32'h3020_0073: begin
              decode_o.commit.is_mret = 1'b1;
              decode_o.illegal = 1'b0;
            end
            default:;
          endcase
        end else begin

          decode_o.gpr.write = 1'b1;
          decode_o.ctrl.alu_op = funct3[2] ? ALU_PASS_B : ALU_PASS_A;
          decode_o.ctrl.op_b_sel = OP_B_IMM;
          decode_o.commit.csr.index = csr_index(instr_i[31:20]);
          case (funct3[1:0])
            2'b01: decode_o.commit.csr.cmd = CSR_RW;
            2'b10: decode_o.commit.csr.cmd = CSR_RS;
            2'b11: decode_o.commit.csr.cmd = CSR_RC;
            default:;
          endcase

          // CSR 置位或清位的源字段为零时只读 CSR，直接写指令始终写入。
          decode_o.commit.csr.write = (decode_o.commit.csr.cmd == CSR_RW) ||
              (instr_i[19:15] != '0);
          decode_o.illegal = (decode_o.commit.csr.cmd == CSR_NONE) ||
              (decode_o.commit.csr.index == CSR_IDX_INVALID) ||
              (decode_o.commit.csr.write && (instr_i[31:30] == 2'b11));
        end
      end

      default:;
    endcase

    // 只把语义上使用的源字段交给数据相关检查，避免无关位引发等待。
    decode_o.reg_addr.rs1_used = (opcode inside
        {OPC_JALR, OPC_BRANCH, OPC_LOAD, OPC_STORE, OPC_OP_IMM, OPC_OP}) ||
        ((opcode == OPC_SYSTEM) && (decode_o.commit.csr.cmd != CSR_NONE) && !funct3[2]);
    decode_o.reg_addr.rs2_used = opcode inside {OPC_BRANCH, OPC_STORE, OPC_OP};

    decode_o.gpr.ready = decode_o.gpr.write && (decode_o.ctrl.mem_cmd != MEM_LOAD) &&
        (decode_o.commit.csr.cmd == CSR_NONE);
    // RV32E 只允许 x0 至 x15，检查本指令实际用到的寄存器编号最高位。
    if (Rve && ((decode_o.gpr.write && instr_i[11]) ||
                (decode_o.reg_addr.rs1_used && instr_i[19]) ||
                (decode_o.reg_addr.rs2_used && instr_i[24])))
      decode_o.illegal = 1'b1;
  end

endmodule
