#pragma once

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

// 读完数字后把位置留在 end。调用方可以接着读逗号或下一个参数。
static inline bool parse_u64(const char *text, int base, char **end,
                             uint64_t *out) {
  while (isspace((unsigned char)*text)) ++text;
  // strtoull 也接受负号，这里的地址和次数只收非负数。
  if (*text == '-') return false;

  errno = 0;
  uint64_t value = strtoull(text, end, base);
  if (*end == text || errno == ERANGE) return false;
  *out = value;
  return true;
}

// 模型读出的是字节，按 RISC-V 的小端顺序拼成数值。
static inline uint32_t read_le(const uint8_t *bytes, size_t size) {
  uint32_t value = 0;
  for (size_t i = 0; i < size; ++i) {
    value |= (uint32_t)bytes[i] << (8 * i);
  }
  return value;
}

static inline void write_le(uint8_t *bytes, size_t size, uint64_t value) {
  for (size_t i = 0; i < size; ++i) {
    bytes[i] = (uint8_t)(value >> (8 * i));
  }
}
