#include "local.h"

#if CONFIG_HAS_DEVICE_CLINT
static bool clint_read(void *opaque, uint32_t offset, unsigned len,
                       word_t *data) {
  const Clint *clint = opaque;
  // mtime 按低、高两个 32 位字读取。REF 中计数保持为零。
  if (len != sizeof(uint32_t))
    return false;
  if (offset == CONFIG_DEVICE_CLINT_MTIME_OFFSET) {
    *data = (word_t)clint->mtime;
    return true;
  }
  if (offset == CONFIG_DEVICE_CLINT_MTIME_OFFSET + sizeof(uint32_t)) {
    *data = (word_t)(clint->mtime >> 32);
    return true;
  }
  return false;
}
#endif

void clint_init(Clint *clint, AddressSpace *space) {
#if CONFIG_HAS_DEVICE_CLINT
  mmio_map(space, CONFIG_DEVICE_CLINT_BASE, CONFIG_DEVICE_CLINT_SIZE, MEM_READ,
           clint_read, NULL, clint);
#else
  (void)clint;
  (void)space;
#endif
}
