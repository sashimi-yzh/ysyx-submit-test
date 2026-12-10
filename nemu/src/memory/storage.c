#include "storage.h"

#include <errno.h>
#include <string.h>

#include "utils/alloc.h"
#include "utils/endian.h"

typedef struct {
  paddr_t base;
  uint32_t size;
  unsigned permissions;
} MemoryRegionConfig;

#define MEMORY_REGION(name)                                                    \
  {                                                                            \
    .base = CONFIG_MEMORY_##name##_BASE, .size = CONFIG_MEMORY_##name##_SIZE,  \
    .permissions = (CONFIG_MEMORY_##name##_READABLE ? MEM_READ : 0) |          \
                   (CONFIG_MEMORY_##name##_WRITABLE ? MEM_WRITE : 0) |         \
                   (CONFIG_MEMORY_##name##_EXECUTABLE ? MEM_EXECUTE : 0),      \
  }

// 表中只包含当前平台启用的存储区域。
static const MemoryRegionConfig memory_regions[] = {
#if CONFIG_HAS_MEMORY_RAM
    MEMORY_REGION(RAM),
#endif
#if CONFIG_HAS_MEMORY_SRAM
    MEMORY_REGION(SRAM),
#endif
#if CONFIG_HAS_MEMORY_MROM
    MEMORY_REGION(MROM),
#endif
#if CONFIG_HAS_MEMORY_FLASH
    MEMORY_REGION(FLASH),
#endif
#if CONFIG_HAS_MEMORY_PSRAM
    MEMORY_REGION(PSRAM),
#endif
#if CONFIG_HAS_MEMORY_SDRAM
    MEMORY_REGION(SDRAM),
#endif
};
#undef MEMORY_REGION

_Static_assert(sizeof(memory_regions) / sizeof(memory_regions[0]) ==
                   MEMORY_REGION_COUNT,
               "platform memory region count");

static bool pmem_read(void *opaque, uint32_t offset, unsigned len,
                      word_t *data) {
  const uint8_t *bytes = opaque;
  *data = host_read(bytes + offset, len);
  return true;
}

static void pmem_write(void *opaque, uint32_t offset, unsigned len, word_t data) {
  uint8_t *bytes = opaque;
  host_write(bytes + offset, len, data);
}

void storage_init(AddressSpace *space) {
  for (size_t i = 0; i < MEMORY_REGION_COUNT; ++i) {
    const MemoryRegionConfig *region = &memory_regions[i];
    paddr_map(space, region->base, region->size, region->permissions,
              REGION_MEMORY, pmem_read, pmem_write, alloc_zeroed(region->size));
  }
}

void storage_destroy(const AddressSpace *space) {
  for (size_t i = 0; i < space->count; ++i) {
    const AddressRegion *region = &space->regions[i];
    if (region->kind == REGION_MEMORY)
      free(region->opaque);
  }
}

void storage_load_initial_image(const AddressSpace *space, const void *image,
                                size_t size) {
  if (size > CONFIG_IMAGE_MAX_SIZE)
    errx(EXIT_FAILURE, "riscv-nemu: image size %zu exceeds %u bytes", size,
         (unsigned)CONFIG_IMAGE_MAX_SIZE);
  if (size == 0)
    return;
  const AddressRegion *region =
      paddr_find_range(space, CONFIG_IMAGE_LOAD_BASE, size);

  // 装载由宿主完成，访客对 Flash 的只读权限不限制此步骤。
  uint8_t *bytes = region->opaque;
  memcpy(bytes + (CONFIG_IMAGE_LOAD_BASE - region->base), image, size);
}

int storage_debug_read(const AddressSpace *space, uint64_t addr, void *buffer,
                       size_t size) {
  if (size == 0)
    return 0;
  const AddressRegion *region = paddr_find_range(space, addr, size);
  if (region == NULL || region->kind != REGION_MEMORY)
    return EFAULT;
  const uint8_t *bytes = region->opaque;
  memcpy(buffer, bytes + (addr - region->base), size);
  return 0;
}

int storage_replay_write(const AddressSpace *space, paddr_t addr, unsigned len,
                         word_t data) {
  if (len != 1 && len != 2 && len != 4)
    return EINVAL;
  const AddressRegion *region = paddr_find_range(space, addr, len);
  if (region == NULL)
    return EINVAL;
  // 参考模型确认窗口存在即可，回放不重复设备副作用。
  if (region->kind == REGION_MMIO)
    return 0;
  if (!(region->permissions & MEM_WRITE))
    return EINVAL;
  uint8_t *bytes = region->opaque;
  host_write(bytes + (addr - region->base), len, data);
  return 0;
}
