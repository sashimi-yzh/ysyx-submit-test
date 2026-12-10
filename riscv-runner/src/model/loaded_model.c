#define _GNU_SOURCE 1
#include <model/model.h>

#include <dlfcn.h>
#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *load_symbol(void *handle, const char *name) {
  void *symbol = dlsym(handle, name);
  if (!symbol) errx(EXIT_FAILURE, "%s", dlerror());
  return symbol;
}

// 文件名前加 dut- 或 ref-，这样两个实例用同一个库也能分开写日志。
static char *model_output_prefix(const char *dir, const char *path,
                                 rv_sim_role_t role) {
  const char *name = strrchr(path, '/');
  name = name ? name + 1 : path;
  if (strncmp(name, "lib", 3) == 0) name += 3;
  size_t length = strlen(name);
  if (length > 3 && strcmp(name + length - 3, ".so") == 0) length -= 3;
  if (length == 0) {
    name = "model";
    length = strlen(name);
  }

  const char *role_name = role == RV_SIM_ROLE_DUT ? "dut" : "ref";
  char *prefix;
  if (asprintf(&prefix, "%s/%s-%.*s", dir, role_name, (int)length, name) < 0) {
    err(EXIT_FAILURE, "format model output path");
  }
  return prefix;
}

void model_open(LoadedModel *model, const char *dir, const char *path,
                rv_sim_role_t role, const void *image, size_t size) {
  model->path = path;
  model->handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
  if (!model->handle) errx(EXIT_FAILURE, "%s", dlerror());

  void *handle = model->handle;
  rv_sim_model_t *(*create)(const rv_sim_runtime_config_t *, const void *,
                            size_t) = load_symbol(handle, "rv_sim_create_with_image");
  model->execute_instruction = load_symbol(handle, "rv_sim_execute_instruction");
  model->execute_behavior = NULL;
  // 跳过差分时，只有 REF 需要按 DUT 的记录补上这一步。
  if (role == RV_SIM_ROLE_REF) {
    model->execute_behavior = load_symbol(handle, "rv_sim_execute_behavior");
  }
  model->read_register = load_symbol(handle, "rv_sim_read_register");
  model->read_memory = dlsym(handle, "rv_sim_read_memory");
  model->destroy = load_symbol(handle, "rv_sim_destroy");

  char *prefix = model_output_prefix(dir, path, role);
  rv_sim_runtime_config_t config = {.role = role, .output_path_prefix = prefix};
  // 创建函数会把模型后续要用的输出路径保存下来。
  model->instance = create(&config, image, size);
  free(prefix);
  if (!model->instance) errx(EXIT_FAILURE, "%s: cannot create model", path);
}

void model_close(LoadedModel *model) {
  // 先销毁实例，再卸载库。销毁函数本身也在库里。
  model->destroy(model->instance);
  dlclose(model->handle);
}

int model_read_register(const LoadedModel *model, rv_sim_reg_kind_t kind,
                        uint32_t index, uint64_t *out) {
  return model->read_register(model->instance, kind, index, out);
}

int model_read_memory(const LoadedModel *model, uint64_t addr, void *buf,
                      size_t size) {
  if (!model->read_memory) return ENOSYS;
  return model->read_memory(model->instance, addr, buf, size);
}
