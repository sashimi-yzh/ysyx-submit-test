#pragma once

#include <stdint.h>
#include <stdio.h>

typedef struct {
  FILE *log;
  int received;
  uint8_t dll, dlm, ier, fcr, lcr, mcr, msr, scr;
} Uart16550;

void uart_reset(Uart16550 *uart);
uint8_t uart_read(Uart16550 *uart, uint32_t offset);
void uart_write(Uart16550 *uart, uint32_t offset, uint8_t data);
