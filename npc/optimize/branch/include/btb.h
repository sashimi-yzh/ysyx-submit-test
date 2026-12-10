#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  uint32_t sets;
  uint32_t ways;
  uint32_t pc_bits;
  uint32_t target_bits;
  uint32_t jal_btb_entries;
  bool enabled;
  bool lru;
  bool jal_btb;
} BtbConfig;

typedef struct {
  bool hit;
  uint32_t target;
  bool jal;
  bool backward;
} BtbPrediction;

typedef struct BtbEntry BtbEntry;

typedef struct {
  uint32_t sets;
  uint32_t ways;
  BtbEntry *entries;
  uint32_t *rr_next;
} BtbTable;

typedef struct {
  BtbConfig config;
  BtbTable branch;
  BtbTable jal;
} Btb;

Btb btb_create(BtbConfig config);
BtbPrediction btb_lookup(const Btb *btb, uint32_t pc);
void btb_update(Btb *btb, uint32_t pc, uint32_t target, bool jal);
void btb_destroy(Btb *btb);
