#include <am.h>
#include <klib.h>
#include "ioe/ioe.h"
#include "platform.h"

extern char _heap_start, _heap_end;
int main(const char *args);

Area heap = RANGE(&_heap_start, &_heap_end);
static const char mainargs[MAINARGS_MAX_LEN] = TOSTRING(MAINARGS_PLACEHOLDER); // defined in CFLAGS

static void report_hart_identity(void) {
  uint32_t mvendorid;
  uint32_t marchid;
  // 使用 CSR 的数值编号，避免依赖特定版本汇编器是否内建助记符名称。
  asm volatile("csrr %0, 0xf11" : "=r"(mvendorid));
  asm volatile("csrr %0, 0xf12" : "=r"(marchid));

  printf("mvendorid = 0x%08x (ysyx)\n", mvendorid);
  printf("marchid = %u (0x%08x)\n", marchid, marchid);

#if CONFIG_HAS_DEVICE_GPIO
  // GPIO SEG 的八个半字节依次驱动八位数码管，故写入学号的 packed BCD。
  outl((uintptr_t)CONFIG_DEVICE_GPIO_BASE + CONFIG_DEVICE_GPIO_SEG_OFFSET, 0x25080230u);
#endif
}

void putch(char ch) {
  __am_uart_putch(ch);
}

void halt(int code) {
  asm volatile("mv a0, %0; ebreak" : :"r"(code));
  while (1);
}

void _trm_init(void) {
  // 启动代码已准备好数据段并清零 BSS。
  __am_uart_init();
  // 在进入其余启动代码和 main 前安装兜底 trap 入口；应用随后仍可替换 handler。
  cte_init(NULL);
  report_hart_identity();
  int ret = main(mainargs);
  halt(ret);
}
