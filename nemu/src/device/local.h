#ifndef NEMU_DEVICE_LOCAL_H
#define NEMU_DEVICE_LOCAL_H

#include "device/device.h"
#include "io/mmio.h"

// 设备调度层使用的各外设入口。
void clint_init(Clint *clint, AddressSpace *space);
void uart_init(Uart16550 *uart, AddressSpace *space, Logger *logger,
               DeviceMode mode);
void spi_init(uint8_t **bytes, AddressSpace *space, DeviceMode mode);
void gpio_init(uint8_t **bytes, AddressSpace *space, DeviceMode mode);

void ps2_init(Ps2 *ps2, AddressSpace *space, DeviceMode mode);
void ps2_destroy(void);
void ps2_enqueue_key(Ps2 *ps2, uint32_t scancode, bool keydown);

void vga_init(Vga *vga, AddressSpace *space, DeviceMode mode);
void vga_destroy(Vga *vga);
void vga_update(Vga *vga);

#endif
