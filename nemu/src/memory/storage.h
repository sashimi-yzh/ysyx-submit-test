#ifndef NEMU_MEMORY_STORAGE_H
#define NEMU_MEMORY_STORAGE_H

#include "memory/paddr.h"

// 普通存储的缓冲区由地址表记录，由本模块释放。
void storage_init(AddressSpace *space);
void storage_destroy(const AddressSpace *space);
// 仅在创建实例时使用。未被镜像覆盖的字节来自 storage_init 的零填充分配。
void storage_load_initial_image(const AddressSpace *space, const void *image,
                                size_t size);

// 调试读取仅访问普通存储，不触发设备读回调。
int storage_debug_read(const AddressSpace *space, uint64_t addr, void *buffer,
                       size_t size);

// 校验访问后写入普通存储。映射到 MMIO 的写回放直接成功。
int storage_replay_write(const AddressSpace *space, paddr_t addr, unsigned len,
                         word_t data);

#endif
