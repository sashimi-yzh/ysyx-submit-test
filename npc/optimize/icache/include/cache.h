#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  uint32_t sets;
  uint32_t ways;
  uint32_t block_bytes;
  bool plru;
} CacheConfig;

typedef struct {
  uint32_t tag;
  bool valid;
} CacheLine;

typedef struct {
  CacheConfig config;
  unsigned offset_bits;
  unsigned index_bits;
  unsigned way_bits;
  CacheLine *lines;
  uint32_t *replacement;
  uint64_t accesses;
  uint64_t hits;
  uint64_t misses;
} Cache;

Cache cache_create(CacheConfig config);
uint64_t cache_storage_bits(const Cache *cache);
void cache_access(Cache *cache, uint32_t address);
void cache_destroy(Cache *cache);
