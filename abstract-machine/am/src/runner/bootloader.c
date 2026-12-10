#include "platform_config.h"

#if CONFIG_BOOT_FROM_FLASH
#include <stdint.h>

extern char _bootloader_stage2_load_start, _bootloader_stage2_start;
extern char _bootloader_stage2_end;
extern char _text_load_start, _text_start, _text_end;
extern char _rodata_load_start, _rodata_start, _rodata_end;
extern char _data_load_start, _data_start, _data_end;
extern char _bss_start, _bss_end;

void __am_bootloader_stage2(void);

static inline __attribute__((always_inline))
void copy_bytes(char *dst, const char *src, const char *end) {
  // Flash 每次传输一个字。对齐段按字搬运，尾部不足一个字的部分逐字节复制。
  if ((((uintptr_t)dst | (uintptr_t)src) & 3) == 0) {
    while ((uintptr_t)end - (uintptr_t)dst >= sizeof(uint32_t)) {
      *(uint32_t *)dst = *(const uint32_t *)src;
      dst += sizeof(uint32_t);
      src += sizeof(uint32_t);
    }
  }
  while (dst < end) *dst++ = *src++;
}

__attribute__((section(".bootloader.stage1")))
void __am_bootloader_stage1(void) {
  // 一级仍在 Flash 中执行，只搬运能够独立运行的二级函数。
  copy_bytes(&_bootloader_stage2_start, &_bootloader_stage2_load_start,
             &_bootloader_stage2_end);
  __am_bootloader_stage2();
}

__attribute__((section(".bootloader.stage2")))
void __am_bootloader_stage2(void) {
  // 应用段的 VMA 位于 SDRAM，对应初始内容按 LMA 存放在 Flash。
  copy_bytes(&_text_start, &_text_load_start, &_text_end);
  copy_bytes(&_rodata_start, &_rodata_load_start, &_rodata_end);
  copy_bytes(&_data_start, &_data_load_start, &_data_end);

  char *dst = &_bss_start;
  while (dst < &_bss_end) {
    *dst++ = 0;
  }
}
#endif
