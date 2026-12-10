#include "mmio.h"

void mmio_map(AddressSpace *space, paddr_t base, uint32_t size,
              unsigned permissions, MapRead read, MapWrite write, void *opaque) {
  paddr_map(space, base, size, permissions, REGION_MMIO, read, write, opaque);
}

// 占位窗口只保留总线地址，回放时不接触宿主设备。
static bool replay_read(void *opaque, uint32_t offset, unsigned len,
                        word_t *data) {
  (void)opaque;
  (void)offset;
  (void)len;
  *data = 0;
  return true;
}

static void replay_write(void *opaque, uint32_t offset, unsigned len,
                         word_t data) {
  (void)opaque;
  (void)offset;
  (void)len;
  (void)data;
}

void mmio_map_replay(AddressSpace *space, paddr_t base, uint32_t size) {
  mmio_map(space, base, size, MEM_READ | MEM_WRITE, replay_read, replay_write,
           NULL);
}
