#include <klib.h>

#ifndef __ISA_NATIVE__

// 裸机没有进程退出阶段；保留 Itanium C++ ABI 要求的最小符号集合，使局部
// 静态对象能够初始化。析构登记成功返回，但 halt 时不主动执行析构函数。
void *__dso_handle;

int __cxa_guard_acquire(uint64_t *guard) {
  // runner 不支持 MPE，单核环境只需检查 guard 的已初始化字节。
  return *(volatile uint8_t *)guard == 0;
}

void __cxa_guard_release(uint64_t *guard) {
  *(volatile uint8_t *)guard = 1;
}

void __cxa_guard_abort(uint64_t *guard) {
  *(volatile uint8_t *)guard = 0;
}

int __cxa_atexit(void (*destructor)(void *), void *arg, void *dso) {
  (void)destructor;
  (void)arg;
  (void)dso;
  return 0;
}

#endif
