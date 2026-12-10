#ifndef NEMU_UTILS_ENDIAN_H
#define NEMU_UTILS_ENDIAN_H

#include "common.h"

// 调用方先检查范围。按小端逐字节读写，允许宿主地址未对齐。
static inline word_t host_read(const uint8_t *bytes, unsigned len) {
  word_t data = 0;
  for (unsigned i = 0; i < len; ++i) {
    data |= (word_t)bytes[i] << (8 * i);
  }
  return data;
}

static inline void host_write(uint8_t *bytes, unsigned len, word_t data) {
  for (unsigned i = 0; i < len; ++i) {
    bytes[i] = (uint8_t)(data >> (8 * i));
  }
}

#endif
