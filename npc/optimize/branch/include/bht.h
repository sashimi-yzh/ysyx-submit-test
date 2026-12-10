#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum { BHT_NOT_TAKEN, BHT_BTFN, BHT_BIMODAL } BhtMethod;

typedef struct {
  BhtMethod method;
  uint32_t entries;
  uint32_t index_mask;
  uint8_t *counters;
} Bht;

Bht bht_create(BhtMethod method, uint32_t entries);
bool bht_predict(const Bht *bht, uint32_t pc, bool backward);
void bht_update(Bht *bht, uint32_t pc, bool taken);
