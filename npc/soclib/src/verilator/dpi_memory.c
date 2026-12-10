#include "model/model.h"

#include "Vtop__Dpi.h"

static _Thread_local rv_sim_model_t *active_model;

rv_sim_model_t *dpi_bind_model(rv_sim_model_t *model) {
  rv_sim_model_t *previous = active_model;
  active_model = model;
  return previous;
}

void flash_read(int address, int *data) {
  const size_t offset = (size_t)address;
  uint32_t word = 0;
  if (offset < active_model->flash_size) {
    const size_t remaining = active_model->flash_size - offset;
    for (size_t i = 0; i < sizeof(word) && i < remaining; ++i) {
      word |= (uint32_t)active_model->flash[offset + i] << (8 * i);
    }
  }
  *data = (int)word;
}

void mrom_read(int address, int *data) {
  (void)address;
  *data = 0;
}
