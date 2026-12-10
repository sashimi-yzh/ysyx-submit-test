#ifndef NEMU_COMMON_H
#define NEMU_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// RV32 的字、虚拟地址和物理地址均为 32 位。
typedef uint32_t word_t;
typedef uint32_t vaddr_t;
typedef uint32_t paddr_t;

#endif
