#include <klib.h>
#include "ioe.h"

typedef void (*handler_t)(void *buf);

#define ZERO_REG(reg) \
  static void zero_##reg(void *buf) { *(AM_##reg##_T *)buf = (AM_##reg##_T) {0}; }
ZERO_REG(AUDIO_CONFIG)
ZERO_REG(AUDIO_STATUS)
ZERO_REG(DISK_CONFIG)
ZERO_REG(DISK_STATUS)
ZERO_REG(NET_CONFIG)
ZERO_REG(NET_STATUS)
#undef ZERO_REG

static void ignore_write(void *buf) {
  (void)buf;
}

static const struct {
  handler_t handler;
  bool write;
} lut[] = {
  [AM_UART_CONFIG]  = {__am_uart_config, false},
  [AM_UART_TX]      = {__am_uart_tx, true},
  [AM_UART_RX]      = {__am_uart_rx, false},
  [AM_TIMER_CONFIG] = {__am_timer_config, false},
  [AM_TIMER_RTC]    = {__am_timer_rtc, false},
  [AM_TIMER_UPTIME] = {__am_timer_uptime, false},
  [AM_INPUT_CONFIG] = {__am_input_config, false},
  [AM_INPUT_KEYBRD] = {__am_input_keybrd, false},
  [AM_GPU_CONFIG]   = {__am_gpu_config, false},
  [AM_GPU_STATUS]   = {__am_gpu_status, false},
  [AM_GPU_FBDRAW]   = {__am_gpu_fbdraw, true},
  [AM_GPU_MEMCPY]   = {ignore_write, true},
  [AM_GPU_RENDER]   = {ignore_write, true},
  [AM_AUDIO_CONFIG] = {zero_AUDIO_CONFIG, false},
  [AM_AUDIO_CTRL]   = {ignore_write, true},
  [AM_AUDIO_STATUS] = {zero_AUDIO_STATUS, false},
  [AM_AUDIO_PLAY]   = {ignore_write, true},
  [AM_DISK_CONFIG]  = {zero_DISK_CONFIG, false},
  [AM_DISK_STATUS]  = {zero_DISK_STATUS, false},
  [AM_DISK_BLKIO]   = {ignore_write, true},
  [AM_NET_CONFIG]   = {zero_NET_CONFIG, false},
  [AM_NET_STATUS]   = {zero_NET_STATUS, false},
  [AM_NET_TX]       = {ignore_write, true},
  [AM_NET_RX]       = {ignore_write, true},
};

bool ioe_init(void) {
  __am_uart_init();
  __am_input_init();
  return true;
}

static void access_reg(int reg, void *buf, bool write) {
  if ((unsigned)reg < LENGTH(lut) && lut[reg].handler && lut[reg].write == write) {
    lut[reg].handler(buf);
    return;
  }
  printf("platform IOE: cannot %s DEVREG %d\n", write ? "write" : "read", reg);
  halt(1);
}

void ioe_read(int reg, void *buf) {
  access_reg(reg, buf, false);
}

void ioe_write(int reg, void *buf) {
  access_reg(reg, buf, true);
}
