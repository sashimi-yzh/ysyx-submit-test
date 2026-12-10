#include <am.h>

bool mpe_init(void (*entry)()) {
  // runner 契约没有多核启动协议，不能声称支持 MPE。
  (void)entry;
  return false;
}

int cpu_count() {
  return 1;
}

int cpu_current() {
  return 0;
}

int atomic_xchg(int *addr, int newval) {
  // 基础 ISA 不含 A 扩展；单核环境下用关中断临界区实现原子交换。
  bool was_enabled = ienabled();
  iset(false);
  int old = *(volatile int *)addr;
  *(volatile int *)addr = newval;
  if (was_enabled) iset(true);
  return old;
}
