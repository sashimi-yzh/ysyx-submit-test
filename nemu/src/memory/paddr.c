#include "memory/paddr.h"

void paddr_map(AddressSpace *space, paddr_t base, uint32_t size,
               unsigned permissions, RegionKind kind, MapRead read,
               MapWrite write, void *opaque) {
  space->regions[space->count++] = (AddressRegion){
      .base = base,
      .size = size,
      .permissions = permissions,
      .kind = kind,
      .read = read,
      .write = write,
      .opaque = opaque,
  };
}

const AddressRegion *paddr_find_range(const AddressSpace *space, uint64_t addr,
                                     size_t size) {
  for (size_t i = 0; i < space->count; ++i) {
    const AddressRegion *region = &space->regions[i];
    if (addr < region->base)
      continue;
    const uint64_t offset = addr - region->base;
    if (offset < region->size && size <= region->size - offset)
      return region;
  }
  return NULL;
}

bool paddr_read(const AddressSpace *space, paddr_t addr, unsigned len,
                MemPermission permission, word_t *data, RegionKind *kind) {
  const AddressRegion *region = paddr_find_range(space, addr, len);
  if (region == NULL || !(region->permissions & permission))
    return false;
  if (!region->read(region->opaque, addr - region->base, len, data))
    return false;
  *kind = region->kind;
  return true;
}

bool paddr_write(const AddressSpace *space, paddr_t addr, unsigned len,
                 word_t data, RegionKind *kind) {
  const AddressRegion *region = paddr_find_range(space, addr, len);
  if (region == NULL || !(region->permissions & MEM_WRITE))
    return false;
  region->write(region->opaque, addr - region->base, len, data);
  *kind = region->kind;
  return true;
}
