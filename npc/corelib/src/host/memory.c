#include "host/memory.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "model/platform.h"

static bool contains(uint64_t addr, size_t size, uint32_t base, uint32_t length) {
  return size != 0 && addr >= base && addr - base < length && size <= length - (addr - base);
}

void memory_init(Memory *memory, FILE *uart_log) {
  memory->ram = calloc(CONFIG_MEMORY_RAM_SIZE, 1);
  if (!memory->ram) abort();
  memory->uart.log = uart_log;
}

void memory_load(Memory *memory, const void *image, size_t size) {
  if (size != 0)
    memcpy(memory->ram + (CONFIG_IMAGE_LOAD_BASE - CONFIG_MEMORY_RAM_BASE), image, size);
}

int memory_debug_read(const Memory *memory, uint64_t address, void *buffer, size_t size) {
  if (size == 0) return 0;
  if (!contains(address, size, CONFIG_MEMORY_RAM_BASE, CONFIG_MEMORY_RAM_SIZE)) return EFAULT;
  memcpy(buffer, memory->ram + (address - CONFIG_MEMORY_RAM_BASE), size);
  return 0;
}

bool memory_is_mmio(uint32_t address, size_t size) {
  return CONFIG_HAS_DEVICE_UART16550 &&
         contains(address, size, CONFIG_DEVICE_UART16550_BASE, CONFIG_DEVICE_UART16550_SIZE);
}

bool memory_access(Memory *memory, uint32_t address, bool instruction, bool write, unsigned size,
                   uint32_t data, uint8_t strobes, uint32_t *result) {
  *result = 0;
  if (size > 2) return false;
  const unsigned bytes = 1u << size;
  if ((address & (bytes - 1)) || (instruction && (write || bytes != 4))) return false;

  const bool ram = contains(address, bytes, CONFIG_MEMORY_RAM_BASE, CONFIG_MEMORY_RAM_SIZE);
  if (ram) {
    if (instruction && !CONFIG_MEMORY_RAM_EXECUTABLE) return false;
    if (write && !CONFIG_MEMORY_RAM_WRITABLE) return false;
    if (!instruction && !write && !CONFIG_MEMORY_RAM_READABLE) return false;
  } else if (instruction || !memory_is_mmio(address, bytes)) {
    return false;
  }

  const uint32_t offset = address - (ram ? CONFIG_MEMORY_RAM_BASE : CONFIG_DEVICE_UART16550_BASE);
  const unsigned lane = address & 3u;
  if (write && (strobes & ~(((1u << bytes) - 1u) << lane))) return false;
  for (unsigned i = 0; i < bytes; ++i) {
    const unsigned shift = 8 * (lane + i);
    if (write) {
      if ((strobes & (1u << (lane + i))) == 0) continue;
      const uint8_t byte = data >> shift;
      if (ram)
        memory->ram[offset + i] = byte;
      else
        uart_write(&memory->uart, offset + i, byte);
    } else {
      const uint8_t byte = ram ? memory->ram[offset + i] : uart_read(&memory->uart, offset + i);
      *result |= (uint32_t)byte << shift;
    }
  }
  return true;
}
