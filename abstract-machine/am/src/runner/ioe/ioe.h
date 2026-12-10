#ifndef AM_IOE_H
#define AM_IOE_H

#include <am.h>

void __am_uart_init(void);
void __am_uart_putch(char ch);
void __am_uart_config(void *buf);
void __am_uart_tx(void *buf);
void __am_uart_rx(void *buf);

void __am_timer_config(void *buf);
void __am_timer_rtc(void *buf);
void __am_timer_uptime(void *buf);

void __am_input_init(void);
void __am_input_config(void *buf);
void __am_input_keybrd(void *buf);
bool __am_input_decode(uint8_t scan, AM_INPUT_KEYBRD_T *kbd);

void __am_gpu_config(void *buf);
void __am_gpu_status(void *buf);
void __am_gpu_fbdraw(void *buf);
void __am_gpu_draw(volatile uint32_t *framebuffer, int width, int height,
                   const AM_GPU_FBDRAW_T *ctl);

#endif
