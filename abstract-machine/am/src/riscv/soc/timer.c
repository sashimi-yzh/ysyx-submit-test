#include <am.h>
#include "../riscv.h"

// ysyxSoC 实测仿真吞吐约 294096 个 CPU 周期/秒
#define NPC_CLINT_FREQ_HZ 294096ull

void __am_timer_init() {
}

void __am_timer_uptime(AM_TIMER_UPTIME_T *uptime) {//
  uint32_t hi1, hi2, lo;
  do {
    hi1 = inl(0x0200001c);
    lo  = inl(0x02000018);
    hi2 = inl(0x0200001c);
  } while (hi1 != hi2); 

  uint64_t mtime = ((uint64_t)hi1 << 32) | lo;
  uptime->us = mtime * 1000000ull / NPC_CLINT_FREQ_HZ;
}


void __am_timer_rtc(AM_TIMER_RTC_T *rtc) {

  rtc->second = 0;
  rtc->minute = 0;
  rtc->hour   = 0;
  rtc->day    = 0;
  rtc->month  = 0;
  rtc->year   = 2026;
}
