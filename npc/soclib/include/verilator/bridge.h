#pragma once

#include <riscv_sim_api.h>

#include "verilator/signals.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RtlModel RtlModel;

RtlModel *rtl_create(rv_sim_model_t *model, const char *output_prefix);
void rtl_reset(RtlModel *rtl);
bool rtl_tick(RtlModel *rtl);
bool rtl_sample_retire(const RtlModel *rtl, RetireEvent *out);
void rtl_sample_performance(const RtlModel *rtl, PerformanceCounters *out);
void rtl_destroy(RtlModel *rtl);

rv_sim_model_t *dpi_bind_model(rv_sim_model_t *model);

#ifdef __cplusplus
}
#endif
