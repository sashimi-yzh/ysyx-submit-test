#include "btb.h"

#include <stdlib.h>

struct BtbEntry {
  bool valid;
  uint32_t tag;
  uint32_t target;
  uint32_t age;
  bool jal;
  bool backward;
};

static uint32_t low_mask(uint32_t bits) {
  return bits == 32 ? UINT32_MAX : (UINT32_C(1) << bits) - 1;
}

static BtbTable make_table(uint32_t sets, uint32_t ways, bool lru) {
  BtbTable table = {.sets = sets, .ways = ways};
  table.entries = calloc((size_t)sets * ways, sizeof(*table.entries));
  if (!table.entries) exit(EXIT_FAILURE);
  if (!lru) {
    table.rr_next = calloc(sets, sizeof(*table.rr_next));
    if (!table.rr_next) exit(EXIT_FAILURE);
  }
  return table;
}

Btb btb_create(BtbConfig config) {
  Btb btb = {.config = config};
  if (config.enabled) {
    btb.branch = make_table(config.sets, config.ways, config.lru);
    if (config.jal_btb) btb.jal = make_table(1, config.jal_btb_entries, config.lru);
  }
  return btb;
}

static uint32_t set_index(const BtbTable *table, uint32_t pc) {
  return (pc >> 2) & (table->sets - 1);
}

static BtbPrediction lookup_table(const Btb *btb, const BtbTable *table, uint32_t pc) {
  const BtbEntry *entries = table->entries + (size_t)set_index(table, pc) * table->ways;
  const uint32_t tag = (pc >> 2) & low_mask(btb->config.pc_bits);
  for (uint32_t way = 0; way < table->ways; ++way) {
    const BtbEntry *entry = &entries[way];
    if (entry->valid && entry->tag == tag) {
      const uint32_t target = (pc & ~low_mask(btb->config.target_bits)) | entry->target;
      return (BtbPrediction){true, target, entry->jal, entry->backward};
    }
  }
  return (BtbPrediction){0};
}

BtbPrediction btb_lookup(const Btb *btb, uint32_t pc) {
  if (!btb->config.enabled) return (BtbPrediction){0};
  if (btb->config.jal_btb) {
    const BtbPrediction prediction = lookup_table(btb, &btb->jal, pc);
    if (prediction.hit) return prediction;
  }
  return lookup_table(btb, &btb->branch, pc);
}

void btb_update(Btb *btb, uint32_t pc, uint32_t target, bool jal) {
  if (!btb->config.enabled) return;
  BtbTable *table = btb->config.jal_btb && jal ? &btb->jal : &btb->branch;
  const uint32_t set = set_index(table, pc);
  BtbEntry *entries = table->entries + (size_t)set * table->ways;
  const uint32_t tag = (pc >> 2) & low_mask(btb->config.pc_bits);
  uint32_t selected = table->ways;
  bool hit = false;
  for (uint32_t way = 0; way < table->ways; ++way) {
    if (entries[way].valid && entries[way].tag == tag) {
      selected = way;
      hit = true;
      break;
    }
    if (!entries[way].valid && selected == table->ways) selected = way;
  }

  if (selected == table->ways) {
    if (btb->config.lru) {
      selected = 0;
      for (uint32_t way = 1; way < table->ways; ++way)
        if (entries[way].age > entries[selected].age) selected = way;
    } else {
      selected = table->rr_next[set];
    }
  }

  if (btb->config.lru) {
    const uint32_t old_age = hit ? entries[selected].age : table->ways;
    for (uint32_t way = 0; way < table->ways; ++way)
      if (entries[way].valid && entries[way].age < old_age) ++entries[way].age;
  } else if (!hit) {
    table->rr_next[set] = (selected + 1u) % table->ways;
  }
  entries[selected] = (BtbEntry){.valid = true,
                                 .tag = tag,
                                 .target = target & low_mask(btb->config.target_bits),
                                 .jal = jal,
                                 .backward = ((target - pc) & UINT32_C(0x80000000)) != 0};
}

void btb_destroy(Btb *btb) {
  free(btb->branch.entries);
  free(btb->branch.rr_next);
  free(btb->jal.entries);
  free(btb->jal.rr_next);
}
