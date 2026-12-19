#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    bool valid;
    uint64_t tag;
    uint64_t age;
} CacheLine;

typedef struct {
    const char *trace_path;
    size_t blocks;
    size_t block_size;
    size_t bus_width;
    size_t ways;
    double miss_penalty;
    double beat_penalty;
    bool burst;
} Config;

typedef struct {
    uint64_t accesses;
    uint64_t cacheable;
    uint64_t bypass;
    uint64_t hits;
    uint64_t misses;
} Result;

static void usage(const char *program) {
    printf("用法: %s [选项]\n", program);
    printf("  --trace 文件          PC 序列文件\n");
    printf("  --blocks N            Cache Line 总数（默认: 4）\n");
    printf("  --block-size N        块大小，单位为字节（默认: 16）\n");
    printf("  --bus-width N         总线数据宽度，单位为字节（默认: 4）\n");
    printf("  --ways N              关联度（默认: 1）\n");
    printf("  --mode MODE           传输模式: burst 或 independent（默认: burst）\n");
    printf("  --miss-penalty N      burst 模式为首拍代价，\n");
    printf("                        independent 模式为单次事务代价（默认: 42.0333）\n");
    printf("  --beat-penalty N      burst 每增加一拍的数据代价（默认: 11.6584）\n");
}

static bool is_power_of_two(size_t value) {
    return value != 0 && (value & (value - 1)) == 0;
}

static bool parse_size(const char *text, size_t *value) {
    char *end = NULL;
    errno = 0;
    unsigned long long parsed = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || parsed == 0) {
        return false;
    }
    *value = (size_t)parsed;
    return true;
}

static bool parse_double(const char *text, double *value) {
    char *end = NULL;
    errno = 0;
    double parsed = strtod(text, &end);
    if (errno != 0 || end == text || *end != '\0' || parsed < 0) {
        return false;
    }
    *value = parsed;
    return true;
}

static bool set_default_trace_path(char *path, size_t size) {
    const char *home = getenv("NPC_HOME");
    int len;
    if (home != NULL) {
        len = snprintf(path, size, "%s/build/pc.trace", home);
    } else {
        len = snprintf(path, size, "../../build/pc.trace");
    }
    return len > 0 && (size_t)len < size;
}

static bool parse_args(int argc, char **argv, Config *cfg,
                       char *default_trace, size_t default_trace_size) {
    *cfg = (Config){
        .trace_path = NULL,
        .blocks = 4,
        .block_size = 16,
        .bus_width = 4,
        .ways = 1,
        .miss_penalty = 42.03325,
        .beat_penalty = 11.658375,
        .burst = true,
    };

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            exit(0);
        }

        if (i + 1 >= argc) {
            fprintf(stderr, "%s 缺少参数值\n", argv[i]);
            return false;
        }

        const char *arg = argv[i];
        const char *value = argv[++i];
        if (strcmp(arg, "--trace") == 0) {
            cfg->trace_path = value;
        } else if (strcmp(arg, "--blocks") == 0) {
            if (!parse_size(value, &cfg->blocks)) return false;
        } else if (strcmp(arg, "--block-size") == 0) {
            if (!parse_size(value, &cfg->block_size)) return false;
        } else if (strcmp(arg, "--bus-width") == 0) {
            if (!parse_size(value, &cfg->bus_width)) return false;
        } else if (strcmp(arg, "--ways") == 0) {
            if (!parse_size(value, &cfg->ways)) return false;
        } else if (strcmp(arg, "--mode") == 0) {
            if (strcmp(value, "burst") == 0) {
                cfg->burst = true;
            } else if (strcmp(value, "independent") == 0) {
                cfg->burst = false;
            } else {
                fprintf(stderr, "未知传输模式: %s\n", value);
                return false;
            }
        } else if (strcmp(arg, "--miss-penalty") == 0) {
            if (!parse_double(value, &cfg->miss_penalty)) return false;
        } else if (strcmp(arg, "--beat-penalty") == 0) {
            if (!parse_double(value, &cfg->beat_penalty)) return false;
        } else {
            fprintf(stderr, "未知选项: %s\n", arg);
            return false;
        }
    }

    if (cfg->trace_path == NULL) {
        if (!set_default_trace_path(default_trace, default_trace_size)) {
            fprintf(stderr, "默认 PC 序列路径过长\n");
            return false;
        }
        cfg->trace_path = default_trace;
    }

    if (!is_power_of_two(cfg->blocks) ||
        !is_power_of_two(cfg->block_size) ||
        !is_power_of_two(cfg->bus_width) ||
        cfg->block_size < cfg->bus_width ||
        cfg->block_size % cfg->bus_width != 0 ||
        !is_power_of_two(cfg->ways) ||
        cfg->ways > cfg->blocks ||
        cfg->blocks % cfg->ways != 0 ||
        !is_power_of_two(cfg->blocks / cfg->ways)) {
        fprintf(stderr,
                "块数、块大小、总线宽度、关联度和组数必须是 2 的幂，"
                "并且关联度必须能整除块数\n");
        return false;
    }
    return true;
}

static bool is_cacheable(uint32_t pc) {
    return (pc >= UINT32_C(0x20000000) &&
            pc < UINT32_C(0x20001000)) ||
           (pc >= UINT32_C(0x30000000) &&
            pc < UINT32_C(0x40000000)) ||
           (pc >= UINT32_C(0x80000000) &&
            pc < UINT32_C(0x80400000)) ||
           (pc >= UINT32_C(0xa0000000) &&
            pc < UINT32_C(0xa8000000)) ||
           (pc >= UINT32_C(0xc0000000));
}

static bool load_trace(const char *path, const Config *cfg, Result *result) {
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        fprintf(stderr, "无法打开 PC 序列文件: %s\n", path);
        return false;
    }

    size_t sets = cfg->blocks / cfg->ways;
    CacheLine *cache = calloc(cfg->blocks, sizeof(*cache));
    if (cache == NULL) {
        fprintf(stderr, "无法分配 Cache 元数据\n");
        fclose(fp);
        return false;
    }

    uint64_t clock = 0;
    char line[256];
    while (fgets(line, sizeof(line), fp) != NULL) {
        char *end = NULL;
        errno = 0;
        unsigned long parsed = strtoul(line, &end, 16);
        if (errno != 0 || end == line || parsed > UINT32_MAX) {
            continue;
        }
        while (*end == ' ' || *end == '\t' ||
               *end == '\r' || *end == '\n') {
            end++;
        }
        if (*end != '\0') continue;

        uint32_t pc = (uint32_t)parsed;
        clock++;
        result->accesses++;
        if (!is_cacheable(pc)) {
            result->bypass++;
            continue;
        }

        result->cacheable++;
        uint64_t block_number = pc / cfg->block_size;
        size_t set_index = (size_t)(block_number % sets);
        uint64_t tag = block_number / sets;
        size_t base = set_index * cfg->ways;

        bool hit = false;
        size_t victim = base;
        uint64_t oldest_age = cache[base].age;
        for (size_t way = 0; way < cfg->ways; way++) {
            size_t index = base + way;
            CacheLine *cache_line = &cache[index];
            if (cache_line->valid && cache_line->tag == tag) {
                hit = true;
                cache_line->age = clock;
                break;
            }
            if (!cache_line->valid) {
                victim = index;
                oldest_age = 0;
            } else if (cache_line->age < oldest_age) {
                oldest_age = cache_line->age;
                victim = index;
            }
        }

        if (hit) {
            result->hits++;
        } else {
            result->misses++;
            cache[victim].valid = true;
            cache[victim].tag = tag;
            cache[victim].age = clock;
        }
    }

    free(cache);
    fclose(fp);
    return true;
}

int main(int argc, char **argv) {
    Config cfg;
    char default_trace[4096];
    if (!parse_args(argc, argv, &cfg, default_trace, sizeof(default_trace))) {
        usage(argv[0]);
        return 1;
    }

    Result result = {0};
    if (!load_trace(cfg.trace_path, &cfg, &result)) {
        return 1;
    }

    double hit_rate = result.cacheable == 0
                    ? 0.0
                    : 100.0 * result.hits / result.cacheable;
    double beats_per_miss = (double)cfg.block_size / cfg.bus_width;
    double transactions_per_miss =
        cfg.burst ? 1.0 : beats_per_miss;
    double effective_miss_penalty =
        cfg.burst
        ? cfg.miss_penalty + (beats_per_miss - 1.0) * cfg.beat_penalty
        : cfg.miss_penalty * transactions_per_miss;
    double tmt = result.misses * effective_miss_penalty;
    double amat = 1.0 +
                  (result.cacheable == 0 ? 0.0 :
                   tmt / result.cacheable);

    printf("PC 序列文件: %s\n", cfg.trace_path);
    printf("Cache 配置: 块数=%zu 块大小=%zu 关联度=%zu 组数=%zu\n",
           cfg.blocks, cfg.block_size, cfg.ways, cfg.blocks / cfg.ways);
    printf("总线数据位宽: %zu 字节\n", cfg.bus_width);
    printf("传输模式: %s\n", cfg.burst ? "AXI 突发" : "独立事务");
    printf("每次缺失数据拍数: %.0f\n", beats_per_miss);
    printf("每次缺失总线事务数: %.0f\n", transactions_per_miss);
    printf("访问总次数: %" PRIu64 "\n", result.accesses);
    printf("可缓存访问次数: %" PRIu64 "\n", result.cacheable);
    printf("绕过次数: %" PRIu64 "\n", result.bypass);
    printf("命中次数: %" PRIu64 "\n", result.hits);
    printf("未命中次数: %" PRIu64 "\n", result.misses);
    printf("命中率: %.4f%%\n", hit_rate);
    printf("首拍缺失代价: %.2f 周期\n", cfg.miss_penalty);
    if (cfg.burst)
        printf("后续每拍代价: %.4f 周期\n", cfg.beat_penalty);
    printf("平均缺失代价: %.2f 周期\n", effective_miss_penalty);
    printf("总缺失时间（TMT）: %.2f 周期\n", tmt);
    printf("平均访存时间（AMAT）: %.2f 周期\n", amat);
    return 0;
}
