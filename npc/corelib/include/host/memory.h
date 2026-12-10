#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "host/uart.h"

typedef struct {
  uint8_t *ram;
  Uart16550 uart;
} Memory;

void memory_init(Memory *memory, FILE *uart_log);
void memory_load(Memory *memory, const void *image, size_t size);
int memory_debug_read(const Memory *memory, uint64_t address, void *buffer, size_t size);
bool memory_is_mmio(uint32_t address, size_t size);
bool memory_access(Memory *memory, uint32_t address, bool instruction, bool write, unsigned size,
                   uint32_t data, uint8_t strobes, uint32_t *result);
