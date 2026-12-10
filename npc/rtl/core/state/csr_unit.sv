// 维护机器模式 CSR，并根据提交操作更新异常和返回状态。
module ysyx_25080230_csr_unit
  import riscv_core_pkg::*;
(

  input logic clk_i,
  input logic rst_ni,

  csr_read_if.responder csr_read,
  csr_commit_if.consumer commit,
  csr_status_if.producer status
`ifndef SYNTHESIS
  , output riscv_core_pkg::csr_state_payload_t debug_o
`endif
);

  localparam int unsigned MieBit = 3;
  localparam int unsigned MpieBit = 7;
  localparam word_t MstatusMie = 32'd1 << MieBit;
  localparam word_t MstatusMpie = 32'd1 << MpieBit;
  localparam word_t MstatusMpp = 32'd3 << 11;

  csr_state_payload_t state_q, state_d;

  always_comb begin
    unique case (csr_read.index)

      // 厂商和架构标识直接从常量返回。
      CSR_IDX_MVENDORID: csr_read.data = 32'h7973_7978;
      CSR_IDX_MARCHID: csr_read.data = 32'd25080230;
      CSR_IDX_MSTATUS: csr_read.data = state_q.mstatus;
      CSR_IDX_MTVEC: csr_read.data = state_q.mtvec;
      CSR_IDX_MEPC: csr_read.data = state_q.mepc;
      CSR_IDX_MCAUSE: csr_read.data = state_q.mcause;
      CSR_IDX_MTVAL: csr_read.data = state_q.mtval;
      default: csr_read.data = '0;
    endcase
  end

  always_comb begin
    state_d = state_q;

    // 陷入时保存异常现场并关闭 MIE，MRET 时从 MPIE 恢复 MIE。
    unique case (commit.payload.op)
      CSR_COMMIT_TRAP: begin

        state_d.mepc = commit.payload.trap_epc & word_t'(~3);

        state_d.mcause = {{(XLen - 4) {1'b0}}, commit.payload.trap_cause};
        state_d.mtval = commit.payload.trap_tval;
        state_d.mstatus[MpieBit] = state_q.mstatus[MieBit];
        state_d.mstatus[MieBit] = 1'b0;
      end
      CSR_COMMIT_MRET: begin
        state_d.mstatus[MieBit] = state_q.mstatus[MpieBit];
        state_d.mstatus[MpieBit] = 1'b1;
      end
      CSR_COMMIT_WRITE: begin
        unique case (commit.payload.index)
          // 仅保留已实现的中断使能位，MPP 固定在机器模式。
          CSR_IDX_MSTATUS: begin
            state_d.mstatus = (commit.payload.wdata & (MstatusMie | MstatusMpie)) | MstatusMpp;
          end
          // 异常入口和返回地址均清除低两位，保持四字节对齐。
          CSR_IDX_MTVEC: state_d.mtvec = commit.payload.wdata & word_t'(~3);
          CSR_IDX_MEPC: state_d.mepc = commit.payload.wdata & word_t'(~3);
          CSR_IDX_MCAUSE: state_d.mcause = commit.payload.wdata;
          CSR_IDX_MTVAL: state_d.mtval = commit.payload.wdata;
          default:;
        endcase
      end
      default:;
    endcase
  end

  assign status.mtvec = state_q.mtvec;
  assign status.mepc = state_q.mepc;

  always_ff @(posedge clk_i) begin
    if (!rst_ni) begin
      state_q <= '{mstatus: MstatusMpp, mtvec: '0, mepc: '0, mcause: '0, mtval: '0};
    end else begin
      state_q <= state_d;
    end
  end

`ifndef SYNTHESIS
  // 退休观测使用提交计算出的下一状态。
  assign debug_o = state_d;
`endif

endmodule
