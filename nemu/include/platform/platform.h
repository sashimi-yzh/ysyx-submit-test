#ifndef NEMU_PLATFORM_H
#define NEMU_PLATFORM_H

// 构建时选定一套内存和设备地址图。
#define NEMU_PLATFORM_ID_core 3
#define NEMU_PLATFORM_ID_soc 4

#if PLATFORM == NEMU_PLATFORM_ID_core
#include "core.h"
#elif PLATFORM == NEMU_PLATFORM_ID_soc
#include "soc.h"
#else
#error "PLATFORM must be core or soc"
#endif

// 每块已启用的存储或设备各占一个地址区域。
enum {
  MEMORY_REGION_COUNT = CONFIG_HAS_MEMORY_RAM + CONFIG_HAS_MEMORY_SRAM +
                        CONFIG_HAS_MEMORY_MROM + CONFIG_HAS_MEMORY_FLASH +
                        CONFIG_HAS_MEMORY_PSRAM + CONFIG_HAS_MEMORY_SDRAM,
  DEVICE_REGION_COUNT = CONFIG_HAS_DEVICE_CLINT + CONFIG_HAS_DEVICE_UART16550 +
                        CONFIG_HAS_DEVICE_SPI + CONFIG_HAS_DEVICE_GPIO +
                        CONFIG_HAS_DEVICE_PS2 + CONFIG_HAS_DEVICE_VGA,
  ADDRESS_REGION_COUNT = MEMORY_REGION_COUNT + DEVICE_REGION_COUNT,
};

#endif
