#include <am.h>
#include "../riscv.h"

// 独立 NPC + microbench test 实测仿真吞吐约 2336000 个 CPU 周期/秒
#define NPC_CLINT_FREQ_HZ 2336000ull

void __am_timer_init() {
}//

/*old:
void __am_timer_uptime(AM_TIMER_UPTIME_T *uptime) {//
  uint32_t hi1, hi2, lo;
  do {
    hi1 = inl(0x1000001c);
    lo  = inl(0x10000018);
    hi2 = inl(0x1000001c);
  } while (hi1 != hi2); 
  uptime->us = ((uint64_t)hi1 << 32) | lo;
}
*/
void __am_timer_uptime(AM_TIMER_UPTIME_T *uptime) {//
  uint32_t hi1, hi2, lo;
  do {
    hi1 = inl(0x1000001c);
    lo  = inl(0x10000018);
    hi2 = inl(0x1000001c);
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
}//
