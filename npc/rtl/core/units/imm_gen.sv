// 按指令格式重组立即数，补齐分支偏移低位并进行符号扩展。
module ysyx_25080230_imm_gen
  import riscv_core_pkg::*;
(
  input instr_t instr_i,
  output word_t imm_o
);

  always_comb begin
    imm_o = '0;
    case (opcode_e'(instr_i[6:0]))

      OPC_LOAD, OPC_JALR, OPC_OP_IMM: imm_o = {{20{instr_i[31]}}, instr_i[31:20]};
      OPC_STORE: imm_o = {{20{instr_i[31]}}, instr_i[31:25], instr_i[11:7]};
      // B 型偏移的高位分散在编码中，重组后最低位补零。
      OPC_BRANCH: imm_o = {{19{instr_i[31]}}, instr_i[31], instr_i[7], instr_i[30:25],
                          instr_i[11:8], 1'b0};
      OPC_LUI, OPC_AUIPC: imm_o = {instr_i[31:12], 12'b0};
      OPC_JAL: imm_o = {{11{instr_i[31]}}, instr_i[31], instr_i[19:12], instr_i[20],
                       instr_i[30:21], 1'b0};
      OPC_SYSTEM: begin
        // CSR 立即数指令的五位源字段按无符号值扩展。
        if (instr_i[14:12] inside {3'b101, 3'b110, 3'b111})
          imm_o = word_t'(instr_i[19:15]);
      end
      default:;
    endcase
  end

endmodule
