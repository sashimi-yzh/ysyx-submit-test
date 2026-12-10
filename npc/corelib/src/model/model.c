#include "model/model.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "verilator/performance_report.h"

#define RV_SIM_EXPORT __attribute__((visibility("default")))

enum { MAX_CYCLES_PER_INSTRUCTION = 100000 };

static char *output_path(const char *prefix, const char *suffix) {
  const size_t size = strlen(prefix) + strlen(suffix) + 1;
  char *path = malloc(size);
  if (!path) abort();
  snprintf(path, size, "%s%s", prefix, suffix);
  return path;
}

static void commit_retirement(rv_sim_model_t *model, const RetireEvent *event,
                              rv_sim_retire_trace_t *out) {
  *out = (rv_sim_retire_trace_t){0};
  out->pc = event->pc;
  out->instr = event->instr;
  out->instid = event->instid;
  out->gpr_we = event->gpr_we;
  out->gpr_waddr = event->gpr_waddr;
  out->gpr_wdata = event->gpr_wdata;
  out->mem_op = (rv_sim_mem_op_t)event->mem_op;
  out->mem_addr = event->mem_addr;
  out->mem_data = event->mem_data;
  const unsigned size = event->mem_size & 3u;
  out->mem_size = size == 3 ? 0 : 1u << size;
  out->redirect_valid = event->redirect_valid;
  out->redirect_target_pc = event->redirect_target;
  out->trap_taken = event->trap_taken;
  out->csr =
      (rv_sim_csr_state_t){event->mstatus, event->mtvec, event->mepc, event->mcause, event->mtval};
  if (out->mem_op != RV_SIM_MEM_NONE && memory_is_mmio(out->mem_addr, out->mem_size))
    out->skip_difftest = 1;

  model->pc = out->redirect_valid ? out->redirect_target_pc : out->pc + 4u;
  if (out->gpr_we && out->gpr_waddr != 0 && out->gpr_waddr < CONFIG_GPR_COUNT)
    model->gpr[out->gpr_waddr] = out->gpr_wdata;
}

RV_SIM_EXPORT rv_sim_model_t *rv_sim_create_with_image(const rv_sim_runtime_config_t *config,
                                                       const void *image, size_t size) {
  if (config->role != RV_SIM_ROLE_DUT) abort();
  rv_sim_model_t *model = calloc(1, sizeof(*model));
  if (!model) abort();
  const char *prefix = config->output_path_prefix;
  model->performance_path = output_path(prefix, "-perf.log");
  char *log_path = output_path(prefix, ".log");
  FILE *log = fopen(log_path, "w");
  if (!log) {
    perror(log_path);
    abort();
  }
  free(log_path);
  memory_init(&model->memory, log);
  uart_reset(&model->memory.uart);
  model->rtl = rtl_create(model, prefix);
  memory_load(&model->memory, image, size);
  uart_reset(&model->memory.uart);
  rtl_reset(model->rtl);
  model->pc = CONFIG_RESET_VECTOR;
  return model;
}

RV_SIM_EXPORT int rv_sim_execute_instruction(rv_sim_model_t *model, rv_sim_retire_trace_t *out) {
  model->execution_started = true;
  for (unsigned cycle = 0; cycle < MAX_CYCLES_PER_INSTRUCTION; ++cycle) {
    rtl_tick(model->rtl);
    RetireEvent event;
    if (!rtl_sample_retire(model->rtl, &event)) continue;
    commit_retirement(model, &event, out);
    return 0;
  }
  return ETIMEDOUT;
}

RV_SIM_EXPORT int rv_sim_read_register(rv_sim_model_t *model, rv_sim_reg_kind_t kind,
                                       uint32_t index, uint64_t *out) {
  switch (kind) {
    case RV_SIM_REG_PC:
      *out = model->pc;
      return 0;
    case RV_SIM_REG_GPR:
      if (index >= CONFIG_GPR_COUNT) return EINVAL;
      *out = model->gpr[index];
      return 0;
  }
  return EINVAL;
}

RV_SIM_EXPORT int rv_sim_read_memory(rv_sim_model_t *model, uint64_t address, void *buffer,
                                     size_t size) {
  return memory_debug_read(&model->memory, address, buffer, size);
}

RV_SIM_EXPORT void rv_sim_destroy(rv_sim_model_t *model) {
  if (model->execution_started) {
    PerformanceCounters counters;
    rtl_sample_performance(model->rtl, &counters);
    write_performance_report(model->performance_path, &counters);
  }

  rtl_destroy(model->rtl);
  if (fclose(model->memory.uart.log) != 0) abort();
  free(model->memory.ram);
  free(model->performance_path);
  free(model);
}
