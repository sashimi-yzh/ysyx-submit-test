#ifndef NEMU_UTILS_ALLOC_H
#define NEMU_UTILS_ALLOC_H

#include <err.h>
#include <stdlib.h>

static inline void *alloc_zeroed(size_t size) {
  void *buffer = calloc(1, size);
  if (buffer == NULL)
    err(EXIT_FAILURE, "riscv-nemu: calloc(%zu)", size);
  return buffer;
}

#endif
