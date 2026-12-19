#include <am.h>
#include <klib-macros.h>
#include <klib.h>          // memcpy / memset (bootloader 用)

#define UART_BASE 0x10000000L
#define UART_TX  0
#define UART_LCR 3
#define UART_DLL 0
#define UART_DLM 1
#define UART_LSR 5
#define UART_THRE (1 << 5)


extern char _heap_start;
extern char _heap_end;

extern char _text_start, _text_end, _text_lma;
extern char _rodata_start, _rodata_end, _rodata_lma;
extern char _data_extra_start, _data_extra_end, _data_extra_lma;//RTT
extern char _data_start, _data_end, _data_lma;   // 数据段: SDRAM 地址 / SDRAM 结尾 / Flash 里的初值
extern char _bss_extra_start, _bss_extra_end;//RTT
extern char _bss_start, _bss_end;                // .bss 的范围
int main(const char *args);


Area heap = RANGE(&_heap_start, &_heap_end);
static const char mainargs[MAINARGS_MAX_LEN] = TOSTRING(MAINARGS_PLACEHOLDER); // defined in CFLAGS

void putch(char ch) {
  while ((*(volatile uint8_t *)(UART_BASE + UART_LSR) & UART_THRE) == 0) {
    // 等待发送队列变空
  }
  *(volatile uint8_t *)(UART_BASE + UART_TX) = ch;//
}

void halt(int code) {
  asm volatile("mv a0, %0" : : "r"(code));
  asm volatile("ebreak");
  while (1);
}

// 读出只读的机器标识 CSR，用于在串口上确认当前运行的 NPC 身份。
static uint32_t read_mvendorid(void) {
  uint32_t value;
  asm volatile("csrr %0, 0xf11" : "=r"(value));
  return value;
}

static uint32_t read_marchid(void) {
  uint32_t value;
  asm volatile("csrr %0, 0xf12" : "=r"(value));
  return value;
}

static inline __attribute__((always_inline))
void bootloader(void) {
  volatile uint32_t *src;
  volatile uint32_t *dst;
  volatile uint32_t *end;

  //复制 .text 到 SDRAM
  src = (volatile uint32_t *)&_text_lma;
  dst = (volatile uint32_t *)&_text_start;
  end = (volatile uint32_t *)&_text_end;
  while (dst < end) *dst++ = *src++;

  //复制 .rodata 到 SDRAM
  src = (volatile uint32_t *)&_rodata_lma;
  dst = (volatile uint32_t *)&_rodata_start;
  end = (volatile uint32_t *)&_rodata_end;
  while (dst < end) *dst++ = *src++;

  //复制 .data 到 SDRAM
  src = (volatile uint32_t *)&_data_lma;
  dst = (volatile uint32_t *)&_data_start;
  end = (volatile uint32_t *)&_data_end;
  while (dst < end) *dst++ = *src++;

  //复制 RTT的.data_extra 到 SDRAM
  src = (volatile uint32_t *)&_data_extra_lma;
  dst = (volatile uint32_t *)&_data_extra_start;
  end = (volatile uint32_t *)&_data_extra_end;
  while (dst < end) *dst++ = *src++;

  //清零 RTT的.bss_extra
  dst = (volatile uint32_t *)&_bss_extra_start;
  end = (volatile uint32_t *)&_bss_extra_end;
  while (dst < end) *dst++ = 0;

  //清零 SDRAM 中的 .bss
  dst = (volatile uint32_t *)&_bss_start;
  end = (volatile uint32_t *)&_bss_end;
  while (dst < end) *dst++ = 0;

  // 目标程序代码已经复制到 SDRAM，后续取指必须看到这些 store 的结果。
  asm volatile("fence.i");

  //初始化 UART
    // 1. 打开 DLAB，允许访问除数寄存器
  *(volatile uint8_t *)(UART_BASE + UART_LCR) = 0x80;
  // 2. 设置除数低 8 位
  *(volatile uint8_t *)(UART_BASE + UART_DLL) = 0x01;
  // 3. 设置除数高 8 位
  *(volatile uint8_t *)(UART_BASE + UART_DLM) = 0x00;
  // 4. 关闭 DLAB，恢复 8N1 格式
  *(volatile uint8_t *)(UART_BASE + UART_LCR) = 0x03;
}

void _trm_init() {

  bootloader();

  uint32_t vendorid = read_mvendorid();
  uint32_t marchid  = read_marchid();
  printf("mvendorid = 0x%08x\n", (unsigned)vendorid);
  printf("marchid   = %u\n", (unsigned)marchid);

  int ret = main(mainargs);
  halt(ret);
}
