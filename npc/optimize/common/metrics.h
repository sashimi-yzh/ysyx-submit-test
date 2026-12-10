#pragma once

#include <inttypes.h>
#include <stdio.h>

static inline void metric_count(const char *name, uint64_t value) {
  printf("%s\t%" PRIu64 "\n", name, value);
}

static inline void metric_number(const char *name, double value) {
  printf("%s\t%.16e\n", name, value);
}

static inline void metric_ratio(const char *name, uint64_t numerator, uint64_t denominator,
                                double scale) {
  if (denominator == 0)
    printf("%s\tnull\n", name);
  else
    metric_number(name, (double)numerator / denominator * scale);
}
