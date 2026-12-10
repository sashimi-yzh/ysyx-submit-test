#include <stdlib.h>
#include <string.h>

#include "bht.h"
#include "btb.h"
#include "insttrace_bin_reader.h"
#include "metrics.h"

typedef struct {
  uint64_t accesses;
  uint64_t hits;
} Accuracy;

static void count(Accuracy *accuracy, bool hit) {
  ++accuracy->accesses;
  accuracy->hits += hit;
}

static void print_accuracy(const char *group, Accuracy accuracy) {
  char key[64];
  snprintf(key, sizeof(key), "%s_accesses", group);
  metric_count(key, accuracy.accesses);
  snprintf(key, sizeof(key), "%s_hits", group);
  metric_count(key, accuracy.hits);
  snprintf(key, sizeof(key), "%s_misses", group);
  metric_count(key, accuracy.accesses - accuracy.hits);
  snprintf(key, sizeof(key), "%s_hit_rate", group);
  metric_ratio(key, accuracy.hits, accuracy.accesses, 1);
}

static uint64_t replacement_bits(bool lru, uint32_t sets, uint32_t ways) {
  unsigned bits = 0;
  for (uint32_t remaining = ways - 1; remaining != 0; remaining >>= 1) ++bits;
  return (uint64_t)sets * (lru ? ways : 1u) * bits;
}

static void print_cost(const BtbConfig *config, const Bht *bht) {
  const uint64_t entries = config->enabled ? (uint64_t)config->sets * config->ways : 0;
  const uint64_t jal_entries = entries && config->jal_btb ? config->jal_btb_entries : 0;
  const unsigned entry_bits =
      entries ? config->pc_bits + config->target_bits + !config->jal_btb + (bht->method == BHT_BTFN)
              : 0;
  const unsigned jal_entry_bits = jal_entries ? config->pc_bits + config->target_bits : 0;
  const uint64_t replacement =
      entries ? replacement_bits(config->lru, config->sets, config->ways) : 0;
  const uint64_t jal_replacement = jal_entries ? replacement_bits(config->lru, 1, jal_entries) : 0;
  const uint64_t jal_ff = jal_entries * jal_entry_bits + jal_replacement;
  const uint64_t btb_ff = entries * entry_bits + replacement + jal_ff;
  const uint64_t bht_ff = entries ? 2 * (uint64_t)bht->entries : 0;

  metric_count("entries", entries);
  metric_count("entry_bits", entry_bits);
  metric_count("replacement_bits", replacement);
  metric_count("jal_entries", jal_entries);
  metric_count("jal_entry_bits", jal_entry_bits);
  metric_count("jal_replacement_bits", jal_replacement);
  metric_count("jal_btb_ff", jal_ff);
  metric_count("btb_ff", btb_ff);
  metric_count("bht_ff", bht_ff);
  metric_count("total_ff", btb_ff + bht_ff);
}

int main(int argc, char **argv) {
  (void)argc;
  FILE *trace = trace_open(argv[1]);
  const BhtMethod method = strcmp(argv[2], "not-taken") == 0 ? BHT_NOT_TAKEN
                           : strcmp(argv[2], "btfn") == 0    ? BHT_BTFN
                                                             : BHT_BIMODAL;
  Bht bht = bht_create(method, strtoul(argv[3], NULL, 10));
  const BtbConfig config = {
      .enabled = strcmp(argv[4], "none") != 0,
      .sets = strtoul(argv[5], NULL, 10),
      .ways = strtoul(argv[6], NULL, 10),
      .lru = strcmp(argv[7], "lru") == 0,
      .pc_bits = strtoul(argv[8], NULL, 10),
      .target_bits = strtoul(argv[9], NULL, 10),
      .jal_btb = strcmp(argv[10], "true") == 0,
      .jal_btb_entries = strtoul(argv[11], NULL, 10),
  };
  Btb btb = btb_create(config);

  Accuracy total = {0}, control_flow = {0}, non_control_flow = {0};
  Accuracy actual_taken = {0}, actual_not_taken = {0};
  Accuracy predicted_taken = {0}, predicted_not_taken = {0};
  uint64_t direction_hits = 0;

  TraceRecord record;
  while (trace_next(trace, &record)) {
    const BtbPrediction entry = btb_lookup(&btb, record.pc);
    const bool taken = entry.hit && (entry.jal || bht_predict(&bht, record.pc, entry.backward));
    const bool direction_hit = taken == record.taken;
    const bool hit = direction_hit && (!record.taken || entry.target == record.target);
    direction_hits += direction_hit;
    count(&total, hit);
    count(record.kind == RV_INSTTRACE_KIND_NONE ? &non_control_flow : &control_flow, hit);
    count(record.taken ? &actual_taken : &actual_not_taken, hit);
    count(taken ? &predicted_taken : &predicted_not_taken, hit);

    if (record.kind == RV_INSTTRACE_KIND_BRANCH) {
      bht_update(&bht, record.pc, record.taken);
      btb_update(&btb, record.pc, record.target, false);
    } else if (record.kind == RV_INSTTRACE_KIND_JAL) {
      btb_update(&btb, record.pc, record.target, true);
    }
  }

  metric_count("instructions", total.accesses);
  print_cost(&config, &bht);
  metric_count("direction_hits", direction_hits);
  metric_ratio("direction_hit_rate", direction_hits, total.accesses, 1);
  print_accuracy("total", total);
  print_accuracy("control_flow", control_flow);
  print_accuracy("non_control_flow", non_control_flow);
  print_accuracy("actual_taken", actual_taken);
  print_accuracy("actual_not_taken", actual_not_taken);
  print_accuracy("predicted_taken", predicted_taken);
  print_accuracy("predicted_not_taken", predicted_not_taken);
  metric_ratio("mpki", total.accesses - total.hits, total.accesses, 1000);

  free(bht.counters);
  btb_destroy(&btb);
  return fclose(trace) == 0 && fflush(stdout) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
