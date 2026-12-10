#include "ioe.h"
#include "platform.h"

#if CONFIG_HAS_DEVICE_CLINT
static uint64_t read_mtime(void) {
  const uintptr_t address = (uintptr_t)CONFIG_DEVICE_CLINT_BASE +
                            CONFIG_DEVICE_CLINT_MTIME_OFFSET;
  uint32_t high_before;
  uint32_t low;
  uint32_t high_after;

  // RV32 无法原子读取 64 位 mtime。如果低位读取期间高位变化，
  // 重试可避免把回卷前的高位与回卷后的低位拼在一起。
  do {
    high_before = inl(address + sizeof(uint32_t));
    low = inl(address);
    high_after = inl(address + sizeof(uint32_t));
  } while (high_before != high_after);

  return ((uint64_t)high_after << 32) | low;
}
#endif

void __am_timer_config(void *buf) {
  AM_TIMER_CONFIG_T *cfg = buf;
  *cfg = (AM_TIMER_CONFIG_T) {.present = CONFIG_HAS_DEVICE_CLINT};
}

void __am_timer_rtc(void *buf) {
  AM_TIMER_RTC_T *rtc = buf;
  // CLINT 只提供 uptime timebase，不提供日历时钟。
  *rtc = (AM_TIMER_RTC_T) {0};
}

void __am_timer_uptime(void *buf) {
  AM_TIMER_UPTIME_T *uptime = buf;
  *uptime = (AM_TIMER_UPTIME_T) {0};
#if CONFIG_HAS_DEVICE_CLINT
  const uint64_t frequency = CONFIG_DEVICE_CLINT_MTIME_FREQ_HZ;
  const uint64_t ticks = read_mtime();
  const uint64_t seconds = ticks / frequency;
  const uint64_t subticks = ticks % frequency;

  // 先拆出整秒，避免 ticks * 1000000 在除法前提前溢出。
  uptime->us = seconds * 1000000ull +
               subticks * 1000000ull / frequency;
#endif
}
