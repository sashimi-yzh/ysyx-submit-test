#include "ioe.h"
#include "platform.h"

#define UART_REG(offset) ((uintptr_t)CONFIG_DEVICE_UART16550_BASE + (offset))

enum {
  UART_LSR_DATA_READY = 1 << 0,
  UART_LSR_THR_EMPTY = 1 << 5,
  UART_LCR_DLAB = 1 << 7,
  UART_LCR_8N1 = 3,
  UART_FCR_ENABLE_AND_CLEAR = 7,
};

#if CONFIG_HAS_DEVICE_UART16550
// 启动路径与 ioe_init() 共用同一设备，只在第一次调用时配置并清空 FIFO。
static bool initialized;
#endif

void __am_uart_init(void) {
#if CONFIG_HAS_DEVICE_UART16550
  if (initialized) return;

  // divisor=1、8N1，并启用及清空 FIFO；契约没有输入时钟，不推测波特率。
  outb(UART_REG(CONFIG_DEVICE_UART16550_LCR_OFFSET), UART_LCR_DLAB);
  outb(UART_REG(CONFIG_DEVICE_UART16550_DLL_OFFSET), 1);
  outb(UART_REG(CONFIG_DEVICE_UART16550_DLM_OFFSET), 0);
  outb(UART_REG(CONFIG_DEVICE_UART16550_LCR_OFFSET), UART_LCR_8N1);
  outb(UART_REG(CONFIG_DEVICE_UART16550_FCR_OFFSET), UART_FCR_ENABLE_AND_CLEAR);
  initialized = true;
#endif
}

void __am_uart_putch(char ch) {
#if CONFIG_HAS_DEVICE_UART16550
  __am_uart_init();
  // THRE 置位后才能写 THR，避免覆盖尚未发出的字符。
  uintptr_t lsr = UART_REG(CONFIG_DEVICE_UART16550_LSR_OFFSET);
  while ((inb(lsr) & UART_LSR_THR_EMPTY) == 0) {}
  outb(UART_REG(CONFIG_DEVICE_UART16550_THR_OFFSET), (uint8_t)ch);
#else
  (void)ch;
#endif
}

void __am_uart_config(void *buf) {
  AM_UART_CONFIG_T *cfg = buf;
  cfg->present = CONFIG_HAS_DEVICE_UART16550;
}

void __am_uart_tx(void *buf) {
  const AM_UART_TX_T *tx = buf;
  __am_uart_putch(tx->data);
}

void __am_uart_rx(void *buf) {
  AM_UART_RX_T *rx = buf;
  // AM UART 没有独立的“无数据”字段，约定当前无字符时返回 -1。
  rx->data = -1;
#if CONFIG_HAS_DEVICE_UART16550
  __am_uart_init();
  uintptr_t lsr = UART_REG(CONFIG_DEVICE_UART16550_LSR_OFFSET);
  if ((inb(lsr) & UART_LSR_DATA_READY) != 0) {
    rx->data = (char)inb(UART_REG(CONFIG_DEVICE_UART16550_RBR_OFFSET));
  }
#endif
}
