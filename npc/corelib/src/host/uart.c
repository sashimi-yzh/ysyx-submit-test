#include "host/uart.h"

#include <poll.h>
#include <stdbool.h>
#include <stdlib.h>
#include <unistd.h>

#include "model/platform.h"

void uart_reset(Uart16550 *uart) {
  uart->received = -1;
  uart->dll = uart->dlm = uart->ier = uart->fcr = uart->lcr = uart->mcr = uart->msr = uart->scr = 0;
}

uint8_t uart_read(Uart16550 *uart, uint32_t offset) {
  const bool dlab = (uart->lcr & 0x80u) != 0;
  if (offset == CONFIG_DEVICE_UART16550_LSR_OFFSET) {
    // 读线路状态时非阻塞轮询输入，缓存一字节直到接收寄存器被读取。
    if (uart->received < 0) {
      struct pollfd input = {.fd = STDIN_FILENO, .events = POLLIN};
      unsigned char ch;
      if (poll(&input, 1, 0) > 0 && (input.revents & POLLIN) && read(STDIN_FILENO, &ch, 1) == 1)
        uart->received = ch;
    }
    // 发送器始终报告就绪，最低位表示接收缓存中是否有数据。
    return 0x60 | (uart->received >= 0 ? 1 : 0);
  }
  if (offset == CONFIG_DEVICE_UART16550_RBR_OFFSET) {
    if (dlab) return uart->dll;
    // 读取 RBR 会消费当前字节，下一次读线路状态可继续轮询。
    const uint8_t value = uart->received < 0 ? 0 : uart->received;
    uart->received = -1;
    return value;
  }

  if (offset == CONFIG_DEVICE_UART16550_IER_OFFSET) return dlab ? uart->dlm : uart->ier;
  if (offset == CONFIG_DEVICE_UART16550_IIR_OFFSET) return 0x01;
  if (offset == CONFIG_DEVICE_UART16550_LCR_OFFSET) return uart->lcr;
  if (offset == CONFIG_DEVICE_UART16550_MCR_OFFSET) return uart->mcr;
  if (offset == CONFIG_DEVICE_UART16550_MSR_OFFSET) return uart->msr;
  if (offset == CONFIG_DEVICE_UART16550_SCR_OFFSET) return uart->scr;
  return 0;
}

void uart_write(Uart16550 *uart, uint32_t offset, uint8_t data) {
  const bool dlab = (uart->lcr & 0x80u) != 0;
  // DLAB 置位时写除数低字节，清零时向串口发送数据。
  if (offset == CONFIG_DEVICE_UART16550_THR_OFFSET) {
    if (dlab)
      uart->dll = data;
    else {
      if (fputc(data, uart->log) == EOF || fflush(uart->log) != 0) abort();
      if (fputc(data, stdout) == EOF || fflush(stdout) != 0) abort();
    }
  } else if (offset == CONFIG_DEVICE_UART16550_IER_OFFSET) {
    if (dlab)
      uart->dlm = data;
    else
      uart->ier = data;
  } else if (offset == CONFIG_DEVICE_UART16550_FCR_OFFSET)
    uart->fcr = data;
  else if (offset == CONFIG_DEVICE_UART16550_LCR_OFFSET)
    uart->lcr = data;
  else if (offset == CONFIG_DEVICE_UART16550_MCR_OFFSET)
    uart->mcr = data;
  else if (offset == CONFIG_DEVICE_UART16550_MSR_OFFSET)
    uart->msr = data;
  else if (offset == CONFIG_DEVICE_UART16550_SCR_OFFSET)
    uart->scr = data;
}
