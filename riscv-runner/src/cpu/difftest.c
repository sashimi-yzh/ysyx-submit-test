#include "difftest.h"

#include <utils/log.h>

static bool field_diff(DifftestFailure *failure, const char *field,
                       uint64_t dut, uint64_t ref) {
  if (dut == ref) return false;
  failure->field = field;
  failure->dut_value = dut;
  failure->ref_value = ref;
  return true;
}

// 找到第一处差异就返回，报告里会带上这一项的两个值。
static bool retire_diff(DifftestFailure *failure,
                        const rv_sim_retire_trace_t *dut,
                        const rv_sim_retire_trace_t *ref) {
#define DIFF(field) field_diff(failure, #field, dut->field, ref->field)
  if (DIFF(pc) || DIFF(instr) || DIFF(gpr_we)) return true;
  if (dut->gpr_we && (DIFF(gpr_waddr) || DIFF(gpr_wdata))) return true;

  if (DIFF(mem_op)) return true;
  if (dut->mem_op != RV_SIM_MEM_NONE) {
    if (DIFF(mem_size) || DIFF(mem_addr)) return true;
    // 比如字节访问只比较低 8 位，高位可能来自模型的不同实现。
    uint32_t mask = retire_memory_mask(dut->mem_size);
    if (field_diff(failure, "mem_data", dut->mem_data & mask, ref->mem_data & mask)) {
      return true;
    }
  }

  if (DIFF(redirect_valid)) return true;
  if (dut->redirect_valid && DIFF(redirect_target_pc)) return true;
#undef DIFF

#define DIFF_CSR(field) field_diff(failure, #field, dut->csr.field, ref->csr.field)
  return DIFF_CSR(mstatus) || DIFF_CSR(mtvec) || DIFF_CSR(mepc) ||
         DIFF_CSR(mcause) || DIFF_CSR(mtval);
#undef DIFF_CSR
}

bool difftest_step(const LoadedModel *ref, const rv_sim_retire_trace_t *dut,
                   DifftestFailure *failure) {
  // MMIO 的结果可能随设备状态变化，直接让 REF 接受 DUT 这一步的结果。
  if (dut->skip_difftest) {
    int rc = ref->execute_behavior(ref->instance, dut);
    if (rc == 0) return true;

    runner_log(true, "%s: rv_sim_execute_behavior failed: rc=%d\n", ref->path, rc);
    failure->reason = "reference behavior error";
    failure->diagnostic = "rv_sim_execute_behavior has no retire trace output";
    return false;
  }

  // 普通指令由 REF 自己执行，再和 DUT 的退休记录比较。
  int rc = ref->execute_instruction(ref->instance, &failure->retire);
  if (rc != 0) {
    runner_log(true, "%s: rv_sim_execute_instruction failed: rc=%d\n", ref->path, rc);
    failure->reason = "reference execution error";
    failure->diagnostic = "rv_sim_execute_instruction failed before producing a trace";
    return false;
  }

  if (!retire_diff(failure, dut, &failure->retire)) return true;
  failure->reason = "difftest mismatch";
  return false;
}
