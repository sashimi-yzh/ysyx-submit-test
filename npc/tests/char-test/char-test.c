// char-test: SoC 里最简单的输出程序
// 往 UART16550 的发送寄存器写一个字符, 然后死循环
// 地址依据: ysyxSoC/src/SoC.scala:34 (UART @ 0x1000_0000)
//           perip/uart16550/rtl/uart_defines.v:160 (UART_REG_TR = 0, 写用)
#define UART_BASE 0x10000000L
#define UART_TX   0

void _start(void) {
  *(volatile char *)(UART_BASE + UART_TX) = 'A';
 // *(volatile char *)(UART_BASE + UART_TX) = '\n';
  while (1);
}
