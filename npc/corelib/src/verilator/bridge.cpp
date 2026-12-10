#include "verilator/bridge.h"

#include <string>
#include <verilated.h>

#ifdef NPC_WAVE
#include <verilated_fst_c.h>
#endif

#include "Vtop.h"
#include "model/platform.h"

struct RtlModel {
  rv_sim_model_t *model;
  VerilatedContext context;
  Vtop top{&context};
#ifdef NPC_WAVE
  VerilatedFstC wave;
#endif

  explicit RtlModel(rv_sim_model_t *owner) : model(owner) {}
};

static void evaluate(RtlModel *rtl) {
  rv_sim_model_t *previous = dpi_bind_model(rtl->model);
  rtl->top.eval();
  dpi_bind_model(previous);
}

static void advance_time(RtlModel *rtl) {
#ifdef NPC_WAVE
  rtl->wave.dump(rtl->context.time());
#endif
  rtl->context.timeInc(1);
}

static void cycle(RtlModel *rtl) {
  rtl->top.clk_i = 1;
  evaluate(rtl);
  advance_time(rtl);
  rtl->top.clk_i = 0;
  evaluate(rtl);
  advance_time(rtl);
}

RtlModel *rtl_create(rv_sim_model_t *model, const char *output_prefix) {
  auto *rtl = new RtlModel(model);
  rtl->top.boot_pc_i = CONFIG_RESET_VECTOR;

#ifdef NPC_WAVE
  Verilated::traceEverOn(true);
  rtl->top.trace(&rtl->wave, 99);
  rtl->wave.open((std::string(output_prefix) + "-wave.fst").c_str());
#else
  (void)output_prefix;
#endif

  rtl_reset(rtl);
  return rtl;
}

void rtl_reset(RtlModel *rtl) {
  rtl->top.clk_i = 0;
  rtl->top.rst_ni = 0;
  evaluate(rtl);
  advance_time(rtl);
  for (int i = 0; i < 5; ++i) cycle(rtl);
  rtl->top.rst_ni = 1;
  evaluate(rtl);
  advance_time(rtl);
}

void rtl_tick(RtlModel *rtl) { cycle(rtl); }

void rtl_destroy(RtlModel *rtl) {
#ifdef NPC_WAVE
  rtl->wave.close();
#endif
  delete rtl;
}

bool rtl_sample_retire(const RtlModel *model, RetireEvent *out) {
  const Vtop &top = model->top;
  if (top.debug_retire_valid == 0) return false;

#define RETIRE(name) top.debug_retire_##name

  *out = {RETIRE(pc),
          RETIRE(instr),
          RETIRE(instid),
          RETIRE(gpr_we) != 0,
          RETIRE(gpr_waddr),
          RETIRE(gpr_wdata),
          RETIRE(mem_op),
          RETIRE(mem_size),
          RETIRE(mem_addr),
          RETIRE(mem_data),
          RETIRE(redirect_valid) != 0,
          RETIRE(redirect_target),
          RETIRE(mstatus),
          RETIRE(mtvec),
          RETIRE(mepc),
          RETIRE(mcause),
          RETIRE(mtval),
          RETIRE(trap_taken) != 0};
#undef RETIRE
  return true;
}

void rtl_sample_performance(const RtlModel *model, PerformanceCounters *out) {
  const Vtop &top = model->top;
#define PERF(name) top.performance_##name
  out->cycle_count = PERF(cycle_count);
  out->instret_count = PERF(instret_count);
  out->redirect_count = PERF(redirect_count);
  out->if_local_stall_cycle_count = PERF(if_local_stall_cycle_count);

  // 类别索引与 RTL 枚举一致，报告绘制时沿用该顺序。
  for (unsigned i = 0; i < PERF_CLASS_COUNT; ++i) {
    out->classes[i] = {PERF(class_instret_count)[i], PERF(class_id_local_stall_cycle_count)[i],
                       PERF(class_ex_local_stall_cycle_count)[i],
                       PERF(class_mem_local_stall_cycle_count)[i],
                       PERF(class_wb_local_stall_cycle_count)[i]};
  }

  out->imem = {PERF(imem_response_count), PERF(imem_latency_cycle_sum),
               PERF(imem_request_stall_cycle_count), PERF(imem_response_stall_cycle_count)};
  out->dmem = {PERF(dmem_response_count), PERF(dmem_latency_cycle_sum),
               PERF(dmem_request_stall_cycle_count), PERF(dmem_response_stall_cycle_count)};
#undef PERF
}
