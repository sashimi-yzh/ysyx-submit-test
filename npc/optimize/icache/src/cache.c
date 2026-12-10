#include "cache.h"

#include <stdlib.h>

static unsigned log2_floor(uint32_t value) {
  unsigned bits = 0;
  while (value > 1) {
    value >>= 1;
    ++bits;
  }
  return bits;
}

Cache cache_create(CacheConfig config) {
  Cache cache = {
      .config = config,
      .offset_bits = log2_floor(config.block_bytes),
      .index_bits = log2_floor(config.sets),
      .way_bits = log2_floor(config.ways),
  };
  cache.lines = calloc((size_t)config.sets * config.ways, sizeof(*cache.lines));
  cache.replacement = calloc(config.sets, sizeof(*cache.replacement));
  if (!cache.lines || !cache.replacement) exit(EXIT_FAILURE);
  return cache;
}

uint64_t cache_storage_bits(const Cache *cache) {
  const CacheConfig *config = &cache->config;
  const unsigned tag_bits = 32 - cache->offset_bits - cache->index_bits;
  const uint64_t line_bits = UINT64_C(8) * config->block_bytes + tag_bits + 1;
  const unsigned replacement = config->plru ? config->ways - 1 : cache->way_bits;
  return (uint64_t)config->sets * (config->ways * line_bits + replacement);
}

static uint32_t plru_victim(uint32_t tree, unsigned levels) {
  uint32_t node = 0;
  uint32_t way = 0;
  for (unsigned level = 0; level < levels; ++level) {
    const uint32_t direction = (tree >> node) & 1u;
    way = (way << 1) | direction;
    node = node * 2u + 1u + direction;
  }
  return way;
}

static void plru_update(uint32_t *tree, unsigned levels, uint32_t way) {
  uint32_t node = 0;
  for (unsigned level = 0; level < levels; ++level) {
    const uint32_t direction = (way >> (levels - 1u - level)) & 1u;
    *tree &= ~(1u << node);
    *tree |= (direction ^ 1u) << node;
    node = node * 2u + 1u + direction;
  }
}

void cache_access(Cache *cache, uint32_t address) {
  const CacheConfig *config = &cache->config;
  const uint32_t set = (address >> cache->offset_bits) & (config->sets - 1);
  const uint32_t tag = address >> (cache->offset_bits + cache->index_bits);
  CacheLine *lines = cache->lines + (size_t)set * config->ways;
  uint32_t *replacement = &cache->replacement[set];
  uint32_t empty_way = config->ways;

  ++cache->accesses;
  for (uint32_t way = 0; way < config->ways; ++way) {
    if (lines[way].valid && lines[way].tag == tag) {
      ++cache->hits;
      if (config->plru) plru_update(replacement, cache->way_bits, way);
      return;
    }
    if (!lines[way].valid && empty_way == config->ways) empty_way = way;
  }

  ++cache->misses;
  uint32_t victim = empty_way;
  if (victim == config->ways)
    victim = config->plru ? plru_victim(*replacement, cache->way_bits) : *replacement;
  lines[victim] = (CacheLine){.tag = tag, .valid = true};
  if (config->plru)
    plru_update(replacement, cache->way_bits, victim);
  else
    *replacement = (victim + 1u) % config->ways;
}

void cache_destroy(Cache *cache) {
  free(cache->lines);
  free(cache->replacement);
}
