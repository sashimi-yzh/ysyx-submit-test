#ifndef NEMU_MEMORY_PADDR_H
#define NEMU_MEMORY_PADDR_H

#include "common.h"
#include "platform/platform.h"

// 取指与数据读取分别检查执行权限和读取权限。
typedef enum {
  MEM_READ = 1u << 0,
  MEM_WRITE = 1u << 1,
  MEM_EXECUTE = 1u << 2,
} MemPermission;

typedef enum {
  REGION_MEMORY,
  REGION_MMIO,
} RegionKind;

// 后端收到的是区域内偏移。读回调可以拒绝设备未实现的访问。
typedef bool (*MapRead)(void *opaque, uint32_t offset, unsigned len,
                        word_t *data);
typedef void (*MapWrite)(void *opaque, uint32_t offset, unsigned len,
                         word_t data);

typedef struct {
  paddr_t base;
  uint32_t size;
  unsigned permissions;
  RegionKind kind;
  MapRead read;
  MapWrite write;
  void *opaque;
} AddressRegion;

// 普通存储和设备共用一张固定容量的区域表。
typedef struct AddressSpace {
  AddressRegion regions[ADDRESS_REGION_COUNT];
  size_t count;
} AddressSpace;

// 注册平台地址图中已定义的窗口。
void paddr_map(AddressSpace *space, paddr_t base, uint32_t size,
               unsigned permissions, RegionKind kind, MapRead read,
               MapWrite write, void *opaque);
// 执行译码器发出的 1、2 或 4 字节访问，成功时返回区域类型。
bool paddr_read(const AddressSpace *space, paddr_t addr, unsigned len,
                MemPermission permission, word_t *data, RegionKind *kind);
bool paddr_write(const AddressSpace *space, paddr_t addr, unsigned len,
                 word_t data, RegionKind *kind);

// 宿主侧批量访问使用区域本身，不调用后端。
const AddressRegion *paddr_find_range(const AddressSpace *space, uint64_t addr,
                                      size_t size);

#endif
