#include <am.h>

// runner 尚未定义页表所有权和地址空间切换协议。调用方必须先检查
// vme_init() 的返回值，后续接口仅保留公共 AM ABI。
bool vme_init(void* (*pgalloc_f)(int), void (*pgfree_f)(void*)) {
  (void)pgalloc_f;
  (void)pgfree_f;
  return false;
}

void protect(AddrSpace *as) {
  (void)as;
}

void unprotect(AddrSpace *as) {
  (void)as;
}

void map(AddrSpace *as, void *va, void *pa, int prot) {
  (void)as;
  (void)va;
  (void)pa;
  (void)prot;
}

Context *ucontext(AddrSpace *as, Area kstack, void *entry) {
  (void)as;
  (void)kstack;
  (void)entry;
  return NULL;
}
