// 写回级提交通用寄存器与 CSR，并处理异常、返回和 FENCE.I。
module ysyx_25080230_wb_stage
  import riscv_core_pkg::*;
(

  mem_wb_if.consumer mem_wb,
  csr_read_if.requester csr_read,
  csr_commit_if.producer csr_commit,
  csr_status_if.consumer csr_status,
  redirect_if.producer redirect,
  gpr_write_if.producer wb
`ifndef SYNTHESIS
  , output riscv_debug_pkg::writeback_debug_payload_t debug_o
`endif
);

  commit_kind_e commit_kind;
  logic is_csr;
  word_t csr_source, csr_new_value, writeback_value;

  assign mem_wb.ready = 1'b1;
  assign commit_kind = classify_commit(mem_wb.payload.exception.valid, mem_wb.payload.commit);
  assign is_csr = mem_wb.payload.commit.csr.cmd != CSR_NONE;
  assign csr_read.index = mem_wb.payload.commit.csr.index;

  assign csr_source = mem_wb.payload.value;
  // CSR 指令把旧值写入通用寄存器，同时单独计算 CSR 新值。
  assign writeback_value = is_csr ? csr_read.data : mem_wb.payload.value;
  assign wb.payload = '{rd_addr: mem_wb.payload.gpr.addr, wdata: writeback_value};

  always_comb begin
    // CSR 置位和清位需要旧值，直接写则用新操作数。
    case (mem_wb.payload.commit.csr.cmd)
      CSR_RS: csr_new_value = csr_read.data | csr_source;
      CSR_RC: csr_new_value = csr_read.data & ~csr_source;
      default: csr_new_value = csr_source;
    endcase
  end

  always_comb begin
    redirect.valid = 1'b0;
    redirect.payload = '0;
    wb.valid = 1'b0;
    csr_commit.payload = '{
      op: CSR_COMMIT_NONE,
      index: mem_wb.payload.commit.csr.index,
      wdata: csr_new_value,
      trap_epc: mem_wb.payload.pc,
      trap_cause: mem_wb.payload.exception.cause,
      trap_tval: mem_wb.payload.value
    };

    // 只有写回握手才产生架构状态变更和重定向。
    if (mem_wb.fire) begin
      case (commit_kind)
        // 异常入口取 mtvec，异常返回时从 mepc 恢复 PC。
        COMMIT_TRAP: begin
          csr_commit.payload.op = CSR_COMMIT_TRAP;
          redirect.valid = 1'b1;
          redirect.payload.target_pc = csr_status.mtvec;
        end
        COMMIT_MRET: begin
          csr_commit.payload.op = CSR_COMMIT_MRET;
          redirect.valid = 1'b1;

          redirect.payload.target_pc = csr_status.mepc;
        end
        // FENCE.I 从下一条指令重新取指，同时使指令缓存失效。
        COMMIT_FENCE_I: begin

          redirect.valid = 1'b1;
          redirect.payload = '{target_pc: mem_wb.payload.pc + pc_t'(4), imem_invalidate: 1'b1};
        end
        default: begin
          wb.valid = mem_wb.payload.gpr.write && (mem_wb.payload.gpr.ready || is_csr);
          if (is_csr && mem_wb.payload.commit.csr.write)
            csr_commit.payload.op = CSR_COMMIT_WRITE;
        end
      endcase
    end
  end

`ifndef SYNTHESIS
  assign debug_o = '{
    valid: mem_wb.valid, ready: mem_wb.ready, kind: commit_kind,
    gpr_we: wb.valid, gpr_waddr: wb.payload.rd_addr, gpr_wdata: wb.payload.wdata,
    redirect: '{valid: redirect.valid, target_pc: redirect.payload.target_pc}
  };
`endif

endmodule
