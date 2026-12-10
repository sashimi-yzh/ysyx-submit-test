#include "result_report.h"

#include <inttypes.h>
#include <string.h>

#include <utils/disasm.h>
#include <utils/log.h>

static const char *status_name(TestStatus status) {
  switch (status) {
    case TEST_PASS: return "PASS";
    case TEST_FAIL: return "FAIL";
    case TEST_INTERRUPTED: return "INTERRUPTED";
    case TEST_RUNNING: return "RUNNING";
  }
  return "UNKNOWN";
}

static void log_retire(const char *role, const char *path,
                       const rv_sim_retire_trace_t *retire,
                       const char *diagnostic) {
  runner_log(true, "  %s model:  %s\n", role, path);
  // 没拿到退休记录时，至少把模型路径和已知的报错留下来。
  if (!retire) {
    if (diagnostic) {
      runner_log(true, "  %s retire: unavailable (%s)\n", role, diagnostic);
    } else {
      runner_log(true, "  %s retire: unavailable\n", role);
    }
    return;
  }

  runner_log(true, "  %s retire:\n", role);
  runner_log(true, "    instid:      %" PRIu64 "\n", retire->instid);
  char text[DISASM_TEXT_SIZE];
  disassemble(text, retire->pc, retire->instr);
  runner_log(true, "    instruction: pc=0x%08" PRIx32 " instr=0x%08" PRIx32 " asm=%s\n",
             retire->pc, retire->instr, text);
  runner_log(true, "    difftest:    %s\n",
             retire->skip_difftest ? "skipped" : "enabled");

  if (retire->gpr_we) {
    runner_log(true, "    gpr write:   x%u <- 0x%08" PRIx32 "\n",
               (unsigned)retire->gpr_waddr, retire->gpr_wdata);
  } else {
    runner_log(true, "    gpr write:   none\n");
  }

  if (retire->mem_op != RV_SIM_MEM_NONE) {
    bool write = retire->mem_op == RV_SIM_MEM_WRITE;
    runner_log(true,
               "    memory:      %s size=%u addr=0x%08" PRIx32 " %s 0x%08" PRIx32 "\n",
               write ? "write" : "read", (unsigned)retire->mem_size,
               retire->mem_addr, write ? "<-" : "->",
               retire->mem_data & retire_memory_mask(retire->mem_size));
  } else {
    runner_log(true, "    memory:      none\n");
  }

  if (retire->redirect_valid) {
    runner_log(true, "    next pc:     0x%08" PRIx32 " (redirect)\n",
               retire->redirect_target_pc);
  } else {
    runner_log(true, "    next pc:     none\n");
  }

  runner_log(true,
             "    csr:         mstatus=0x%08" PRIx32 " mtvec=0x%08" PRIx32
             " mepc=0x%08" PRIx32 " mcause=0x%08" PRIx32 " mtval=0x%08" PRIx32 "\n",
             retire->csr.mstatus, retire->csr.mtvec, retire->csr.mepc,
             retire->csr.mcause, retire->csr.mtval);
}

void log_test_result(const Runner *runner, const char *reason,
                     const DifftestFailure *failure) {
  // 先换一行，免得摘要紧贴着程序的串口输出。
  runner_log(true, "\ntest result: %s\n  summary:\n    reason:  %s\n",
             status_name(runner->status), reason);
  if (failure && failure->field) {
    if (strcmp(failure->field, "instr") == 0) {
      runner_log(true, "    mismatch: instr\n");
    } else {
      runner_log(true, "    mismatch: %s dut=0x%" PRIx64 " ref=0x%" PRIx64 "\n",
                 failure->field, failure->dut_value, failure->ref_value);
    }
  }

  log_retire("dut", runner->dut->path,
             runner->has_retire ? &runner->last_retire : NULL, NULL);
  if (failure) {
    log_retire("ref", runner->ref->path,
               failure->field ? &failure->retire : NULL, failure->diagnostic);
  }
}
