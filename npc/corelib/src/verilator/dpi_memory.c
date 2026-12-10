#include "model/model.h"

#include "Vtop__Dpi.h"

static _Thread_local rv_sim_model_t *active_model;

rv_sim_model_t *dpi_bind_model(rv_sim_model_t *model) {
  rv_sim_model_t *previous = active_model;
  active_model = model;
  return previous;
}

void dpi_imem_read_sim(unsigned int addr, unsigned int *rdata, svBit *error) {
  *error = !memory_access(&active_model->memory, addr, true, false, 2, 0, 0, rdata);
}

void dpi_dmem_access_sim(unsigned int addr, svBit write, unsigned char size, unsigned int wdata,
                         unsigned char wstrb, unsigned int *rdata, svBit *error) {
  *error = !memory_access(&active_model->memory, addr, false, write, size, wdata, wstrb, rdata);
}
