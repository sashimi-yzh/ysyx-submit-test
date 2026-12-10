#include "local.h"

#include "utils/alloc.h"
#include "utils/endian.h"

#if CONFIG_HAS_DEVICE_SPI
static bool spi_read(void *opaque, uint32_t offset, unsigned len, word_t *data) {
  const uint8_t *bytes = opaque;
  *data = host_read(bytes + offset, len);
  return true;
}

static void spi_write(void *opaque, uint32_t offset, unsigned len, word_t data) {
  uint8_t *bytes = opaque;
  host_write(bytes + offset, len, data);
  const uint32_t control = CONFIG_DEVICE_SPI_CTRL_OFFSET;
  // 写入覆盖 CTRL 起始字节时检查传输请求。
  if (offset <= control && offset + len > control) {
    const word_t value = host_read(bytes + control, 4);
    if ((value & (1u << 8)) != 0) {
      // GO 触发同步空传输，RX 清零并清除 GO 位。
      host_write(bytes + CONFIG_DEVICE_SPI_RX0_OFFSET, 4, 0);
      host_write(bytes + CONFIG_DEVICE_SPI_RX1_OFFSET, 4, 0);
      host_write(bytes + CONFIG_DEVICE_SPI_RX2_OFFSET, 4, 0);
      host_write(bytes + CONFIG_DEVICE_SPI_RX3_OFFSET, 4, 0);
      host_write(bytes + control, 4, value & ~(1u << 8));
    }
  }
}
#endif

void spi_init(uint8_t **bytes, AddressSpace *space, DeviceMode mode) {
#if CONFIG_HAS_DEVICE_SPI
  if (mode == DEVICE_REPLAY) {
    mmio_map_replay(space, CONFIG_DEVICE_SPI_BASE, CONFIG_DEVICE_SPI_SIZE);
    return;
  }
  *bytes = alloc_zeroed(CONFIG_DEVICE_SPI_SIZE);
  mmio_map(space, CONFIG_DEVICE_SPI_BASE, CONFIG_DEVICE_SPI_SIZE,
           MEM_READ | MEM_WRITE, spi_read, spi_write, *bytes);
#else
  (void)bytes;
  (void)space;
  (void)mode;
#endif
}
