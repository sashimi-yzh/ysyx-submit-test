#include "insttrace_bin_reader.h"

#include <stdlib.h>

static uint32_t read_u32(const unsigned char *bytes) {
  return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
         (uint32_t)bytes[3] << 24;
}

FILE *trace_open(const char *path) {
  FILE *trace = fopen(path, "rb");
  if (!trace) {
    perror(path);
    exit(EXIT_FAILURE);
  }
  return trace;
}

bool trace_next(FILE *trace, TraceRecord *record) {
  unsigned char bytes[RV_INSTTRACE_RECORD_SIZE];
  if (fread(bytes, sizeof(bytes), 1, trace) == 0) {
    if (ferror(trace)) {
      perror("instruction trace");
      exit(EXIT_FAILURE);
    }
    return false;
  }
  *record = (TraceRecord){read_u32(bytes + 8), read_u32(bytes + 20), bytes[24], bytes[25] != 0};
  return true;
}
