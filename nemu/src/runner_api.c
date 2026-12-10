#include "model/model.h"

// 共享库默认隐藏内部符号，只导出 runner 的 C 接口。
#define RV_SIM_EXPORT __attribute__((visibility("default")))

RV_SIM_EXPORT rv_sim_model_t *
rv_sim_create_with_image(const rv_sim_runtime_config_t *config,
                         const void *image, size_t size) {
  return model_create(config, image, size);
}

RV_SIM_EXPORT int rv_sim_execute_instruction(rv_sim_model_t *model,
                                             rv_sim_retire_trace_t *out) {
  return model_exec_once(model, out);
}

RV_SIM_EXPORT int rv_sim_execute_behavior(rv_sim_model_t *model,
                                          const rv_sim_retire_trace_t *retire) {
  return model_apply_retire(model, retire);
}

RV_SIM_EXPORT int rv_sim_read_register(rv_sim_model_t *model,
                                       rv_sim_reg_kind_t kind, uint32_t index,
                                       uint64_t *out) {
  return model_read_register(model, kind, index, out);
}

RV_SIM_EXPORT int rv_sim_read_memory(rv_sim_model_t *model, uint64_t address,
                                     void *buffer, size_t size) {
  return model_read_memory(model, address, buffer, size);
}

RV_SIM_EXPORT void rv_sim_destroy(rv_sim_model_t *model) {
  model_destroy(model);
}
