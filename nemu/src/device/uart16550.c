#include "local.h"

#include <poll.h>
#include <unistd.h>

#if CONFIG_HAS_DEVICE_UART16550
static uint8_t read_register(Uart16550 *uart, uint32_t offset) {
  const bool dlab = (uart->lcr & 0x80u) != 0;
  if (offset == CONFIG_DEVICE_UART16550_LSR_OFFSET) {
    // 读状态时轮询标准输入，最多暂存一个字节。
    if (uart->received < 0) {
      struct pollfd input = {.fd = STDIN_FILENO, .events = POLLIN};
      unsigned char ch;
      if (poll(&input, 1, 0) > 0 && (input.revents & POLLIN) &&
          read(STDIN_FILENO, &ch, 1) == 1)
        uart->received = ch;
    }
    // 发送端始终空闲，最低位表示接收缓冲区有数据。
    return 0x60 | (uart->received >= 0 ? 1 : 0);
  }
  if (offset == CONFIG_DEVICE_UART16550_RBR_OFFSET) {
    if (dlab)
      return uart->dll;
    const uint8_t value = (uint8_t)(uart->received < 0 ? 0 : uart->received);
    uart->received = -1;
    return value;
  }

  // DLAB=1 时前两个寄存器切换为波特率除数低、高字节。
  if (offset == CONFIG_DEVICE_UART16550_IER_OFFSET)
    return dlab ? uart->dlm : uart->ier;
  if (offset == CONFIG_DEVICE_UART16550_IIR_OFFSET)
    return 0x01;
  if (offset == CONFIG_DEVICE_UART16550_LCR_OFFSET)
    return uart->lcr;
  if (offset == CONFIG_DEVICE_UART16550_MCR_OFFSET)
    return uart->mcr;
  if (offset == CONFIG_DEVICE_UART16550_MSR_OFFSET)
    return uart->msr;
  if (offset == CONFIG_DEVICE_UART16550_SCR_OFFSET)
    return uart->scr;
  return 0;
}

static void write_register(Uart16550 *uart, uint32_t offset, uint8_t data) {
  const bool dlab = (uart->lcr & 0x80u) != 0;
  if (offset == CONFIG_DEVICE_UART16550_THR_OFFSET) {
    if (dlab)
      uart->dll = data;
    else
      log_putc(uart->logger, (char)data);
  } else if (offset == CONFIG_DEVICE_UART16550_IER_OFFSET) {
    if (dlab)
      uart->dlm = data;
    else
      uart->ier = data;
  } else if (offset == CONFIG_DEVICE_UART16550_FCR_OFFSET) {
    uart->fcr = data;
  } else if (offset == CONFIG_DEVICE_UART16550_LCR_OFFSET) {
    uart->lcr = data;
  } else if (offset == CONFIG_DEVICE_UART16550_MCR_OFFSET) {
    uart->mcr = data;
  } else if (offset == CONFIG_DEVICE_UART16550_SCR_OFFSET) {
    uart->scr = data;
  }
}

static bool uart_read(void *opaque, uint32_t offset, unsigned len, word_t *data) {
  Uart16550 *uart = opaque;
  *data = 0;
  for (unsigned i = 0; i < len; ++i) {
    *data |= (word_t)read_register(uart, offset + i) << (8 * i);
  }
  return true;
}

static void uart_write(void *opaque, uint32_t offset, unsigned len, word_t data) {
  Uart16550 *uart = opaque;
  for (unsigned i = 0; i < len; ++i) {
    write_register(uart, offset + i, (uint8_t)(data >> (8 * i)));
  }
}
#endif

void uart_init(Uart16550 *uart, AddressSpace *space, Logger *logger,
               DeviceMode mode) {
#if CONFIG_HAS_DEVICE_UART16550
  if (mode == DEVICE_REPLAY) {
    mmio_map_replay(space, CONFIG_DEVICE_UART16550_BASE,
                    CONFIG_DEVICE_UART16550_SIZE);
    return;
  }
  uart->logger = logger;
  uart->received = -1;
  mmio_map(space, CONFIG_DEVICE_UART16550_BASE, CONFIG_DEVICE_UART16550_SIZE,
           MEM_READ | MEM_WRITE, uart_read, uart_write, uart);
#else
  (void)uart;
  (void)space;
  (void)logger;
  (void)mode;
#endif
}
