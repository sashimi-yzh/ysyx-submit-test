#include "bht.h"

#include <stdlib.h>
#include <string.h>

Bht bht_create(BhtMethod method, uint32_t entries) {
  Bht bht = {.method = method};
  if (method == BHT_BIMODAL) {
    bht.entries = entries;
    for (uint32_t bits = entries - 1; bits != 0; bits >>= 1)
      bht.index_mask = (bht.index_mask << 1) | 1u;
    bht.counters = malloc(entries);
    if (!bht.counters) exit(EXIT_FAILURE);
    memset(bht.counters, 1, entries);
  }
  return bht;
}

static uint32_t counter_index(const Bht *bht, uint32_t pc) {
  const uint32_t index = (pc >> 2) & bht->index_mask;
  return index < bht->entries ? index : index - bht->entries;
}

bool bht_predict(const Bht *bht, uint32_t pc, bool backward) {
  if (bht->method == BHT_BTFN) return backward;
  return bht->method == BHT_BIMODAL && bht->counters[counter_index(bht, pc)] >= 2;
}

void bht_update(Bht *bht, uint32_t pc, bool taken) {
  if (bht->method != BHT_BIMODAL) return;
  uint8_t *counter = &bht->counters[counter_index(bht, pc)];
  if (taken && *counter < 3) ++*counter;
  if (!taken && *counter > 0) --*counter;
}
