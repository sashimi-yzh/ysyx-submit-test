#include <stdlib.h>
#include <string.h>

#include "cache.h"
#include "insttrace_bin_reader.h"
#include "metrics.h"

int main(int argc, char **argv) {
  (void)argc;
  FILE *trace = trace_open(argv[1]);
  const CacheConfig config = {
      .sets = strtoul(argv[2], NULL, 10),
      .ways = strtoul(argv[3], NULL, 10),
      .block_bytes = strtoul(argv[4], NULL, 10),
      .plru = strcmp(argv[5], "rr") != 0,
  };
  const double head = strtod(argv[6], NULL);
  const double beat = strtod(argv[7], NULL);
  Cache cache = cache_create(config);

  TraceRecord record;
  while (trace_next(trace, &record)) cache_access(&cache, record.pc);

  const double penalty = head + beat * (config.block_bytes / 4 - 1);
  metric_count("accesses", cache.accesses);
  metric_count("hits", cache.hits);
  metric_count("misses", cache.misses);
  metric_ratio("hit_rate", cache.hits, cache.accesses, 1);
  metric_count("bytes", (uint64_t)config.sets * config.ways * config.block_bytes);
  metric_count("total_ff", cache_storage_bits(&cache));
  metric_number("miss_penalty_cycles", penalty);
  metric_ratio("amt", cache.misses, cache.accesses, penalty);

  cache_destroy(&cache);
  return fclose(trace) == 0 && fflush(stdout) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
