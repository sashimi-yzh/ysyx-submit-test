#pragma once

#include "riscv_sim_api.h"

// 一个 DUT 或 REF 实例，连同它所在的动态库和入口函数。
typedef struct {
  const char *path;
  void *handle;
  rv_sim_model_t *instance;
  int (*execute_instruction)(rv_sim_model_t *, rv_sim_retire_trace_t *);
  int (*execute_behavior)(rv_sim_model_t *, const rv_sim_retire_trace_t *);
  int (*read_register)(rv_sim_model_t *, rv_sim_reg_kind_t, uint32_t, uint64_t *);
  int (*read_memory)(rv_sim_model_t *, uint64_t, void *, size_t);
  void (*destroy)(rv_sim_model_t *);
} LoadedModel;

void model_open(LoadedModel *model, const char *dir, const char *path,
                rv_sim_role_t role, const void *image, size_t size);
void model_close(LoadedModel *model);
int model_read_register(const LoadedModel *model, rv_sim_reg_kind_t kind,
                        uint32_t index, uint64_t *out);
// 模型没提供读内存接口时返回 ENOSYS，SDB 据此给出提示。
int model_read_memory(const LoadedModel *model, uint64_t addr, void *buf,
                      size_t size);

// size 是访问的字节数。用这个掩码取出访存数据的有效字节。
static inline uint32_t retire_memory_mask(uint8_t size) {
  switch (size) {
    case 1: return UINT8_MAX;
    case 2: return UINT16_MAX;
    case 4: return UINT32_MAX;
    default: return 0;
  }
}
