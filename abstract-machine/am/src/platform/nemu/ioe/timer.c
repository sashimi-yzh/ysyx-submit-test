#include <am.h>
#include <nemu.h>

void __am_timer_init() {
}

void __am_timer_uptime(AM_TIMER_UPTIME_T *uptime) {//
  uint32_t hi1, hi2, lo;
  do {
    hi1 = inl(RTC_ADDR + 4);
    lo  = inl(RTC_ADDR + 0);
    hi2 = inl(RTC_ADDR + 4);
  } while (hi1 != hi2); 

  uptime->us = ((uint64_t)hi1 << 32) | lo;
}//

void __am_timer_rtc(AM_TIMER_RTC_T *rtc) {
  rtc->second = 0;
  rtc->minute = 0;
  rtc->hour   = 0;
  rtc->day    = 0;
  rtc->month  = 0;
  rtc->year   = 1900;
}
