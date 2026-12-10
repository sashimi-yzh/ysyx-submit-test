#ifndef NEMU_DEVICE_IO_MMIO_H
#define NEMU_DEVICE_IO_MMIO_H

#include "memory/paddr.h"

void mmio_map(AddressSpace *space, paddr_t base, uint32_t size,
              unsigned permissions, MapRead read, MapWrite write, void *opaque);

// 回放窗口的读值固定为零，写入直接成功。
void mmio_map_replay(AddressSpace *space, paddr_t base, uint32_t size);

// 判断给定字节是否落在一个 32 位寄存器内。
static inline bool mmio_register_byte(uint32_t offset, uint32_t reg) {
  return offset >= reg && offset - reg < sizeof(word_t);
}

#endif
