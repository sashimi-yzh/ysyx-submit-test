#include "local.h"

#include "utils/alloc.h"

#if CONFIG_HAS_DEVICE_GPIO
// LED 和数码管保存写入值，拨码开关读零并忽略写入。
static bool gpio_read(void *opaque, uint32_t offset, unsigned len, word_t *data) {
  const uint8_t *bytes = opaque;
  *data = 0;
  for (unsigned i = 0; i < len; ++i) {
    const uint32_t current = offset + i;
    if (!mmio_register_byte(current, CONFIG_DEVICE_GPIO_SWITCH_OFFSET)) {
      *data |= (word_t)bytes[current] << (8 * i);
    }
  }
  return true;
}

static void gpio_write(void *opaque, uint32_t offset, unsigned len, word_t data) {
  uint8_t *bytes = opaque;
  for (unsigned i = 0; i < len; ++i) {
    if (!mmio_register_byte(offset + i, CONFIG_DEVICE_GPIO_SWITCH_OFFSET)) {
      bytes[offset + i] = (uint8_t)(data >> (8 * i));
    }
  }
}
#endif

void gpio_init(uint8_t **bytes, AddressSpace *space, DeviceMode mode) {
#if CONFIG_HAS_DEVICE_GPIO
  if (mode == DEVICE_REPLAY) {
    mmio_map_replay(space, CONFIG_DEVICE_GPIO_BASE, CONFIG_DEVICE_GPIO_SIZE);
    return;
  }
  *bytes = alloc_zeroed(CONFIG_DEVICE_GPIO_SIZE);
  mmio_map(space, CONFIG_DEVICE_GPIO_BASE, CONFIG_DEVICE_GPIO_SIZE,
           MEM_READ | MEM_WRITE, gpio_read, gpio_write, *bytes);
#else
  (void)bytes;
  (void)space;
  (void)mode;
#endif
}
