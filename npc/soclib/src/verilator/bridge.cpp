#include "verilator/bridge.h"

#include <atomic>
#include <string>
#include <verilated.h>

#ifdef NPC_WAVE
#include <verilated_fst_c.h>
#endif

#include "Vtop.h"
#include "Vtop___024root.h"

#include <cstdlib>
#include <SDL.h>
#include <nvboard.h>

void nvboard_bind_all_pins(Vtop *top);

struct RtlModel {
  rv_sim_model_t *model;
  VerilatedContext context;
  Vtop top{&context};
  std::atomic_bool quit_requested{false};
#ifdef NPC_WAVE
  VerilatedFstC wave;
#endif

  explicit RtlModel(rv_sim_model_t *owner) : model(owner) {}
};

static int SDLCALL filter_close_event(void *userdata, SDL_Event *event) {
  if (event->type == SDL_QUIT ||
      (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_CLOSE)) {
    static_cast<RtlModel *>(userdata)->quit_requested.store(true, std::memory_order_relaxed);
    return 0;
  }
  return 1;
}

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
  rtl->top.clock = 0;
  evaluate(rtl);
  advance_time(rtl);
  rtl->top.clock = 1;
  evaluate(rtl);
  advance_time(rtl);
}

RtlModel *rtl_create(rv_sim_model_t *model, const char *output_prefix) {
  auto *rtl = new RtlModel(model);

#ifdef NPC_WAVE
  rtl->context.traceEverOn(true);
  rtl->top.trace(&rtl->wave, 99);
  rtl->wave.open((std::string(output_prefix) + "-wave.fst").c_str());
#else
  (void)output_prefix;
#endif

  rtl_reset(rtl);
  if (setenv("NVBOARD_HOME", YSYX_SOC_NVBOARD_HOME, 0) != 0) std::abort();
  nvboard_bind_all_pins(&rtl->top);
  rtl->top.externalPins_ps2_clk = 0;
  rtl->top.externalPins_ps2_data = 1;
  nvboard_init(1);
  // NVBoard 对关闭事件直接调用 exit，先截获它并交给 runner 收尾。
  SDL_SetEventFilter(filter_close_event, rtl);
  return rtl;
}

void rtl_reset(RtlModel *rtl) {
  rtl->top.clock = 0;
  rtl->top.reset = 1;
  evaluate(rtl);
  for (int i = 0; i < 5; ++i) cycle(rtl);
  rtl->top.reset = 0;
  evaluate(rtl);
  advance_time(rtl);
}

bool rtl_tick(RtlModel *rtl) {
  nvboard_update();
  if (rtl->quit_requested.load(std::memory_order_relaxed)) return false;
  cycle(rtl);
  return true;
}

void rtl_destroy(RtlModel *rtl) {
  rtl->top.clock = 0;
  evaluate(rtl);
  advance_time(rtl);
  SDL_SetEventFilter(nullptr, nullptr);
  nvboard_quit();
#ifdef NPC_WAVE
  rtl->wave.close();
#endif
  rtl->top.final();
  delete rtl;
}

bool rtl_sample_retire(const RtlModel *model, RetireEvent *out) {
  const Vtop &top = model->top;
  const auto &rtl = *top.rootp;
// 探针依赖生成模型中 CPU 实例的层级名称。
#define RETIRE(name) rtl.ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__debug_retire_##name
#define RETIRE_VALID rtl.ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__core_retire_valid
  // 退休有效位未置起时，其余退休字段不代表一条新提交的指令。
  if (RETIRE_VALID == 0) return false;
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
#undef RETIRE_VALID
#undef RETIRE
  return true;
}

void rtl_sample_performance(const RtlModel *model, PerformanceCounters *out) {
  const Vtop &top = model->top;
  const auto &rtl = *top.rootp;
#define PERF(name) rtl.ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__debug_perf_##name
  out->cycle_count = PERF(cycle_count);
  out->instret_count = PERF(instret_count);
  out->redirect_count = PERF(redirect_count);
  out->if_local_stall_cycle_count = PERF(if_local_stall_cycle_count);

  // 以同一类别索引读取各级计数，保持与硬件打包顺序一致。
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
  out->icache = {PERF(icache_request_count),       PERF(icache_hit_count),
                 PERF(icache_hit_response_count),  PERF(icache_hit_latency_cycle_sum),
                 PERF(icache_miss_response_count), PERF(icache_miss_latency_cycle_sum)};
#undef PERF
}
