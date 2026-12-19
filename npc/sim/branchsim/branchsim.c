#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *trace_path;
    uint64_t instructions;
    bool has_instructions;
    double penalty;
    double issue_width;
} Config;

typedef struct {
    uint64_t instructions;
    uint64_t branches;
    uint64_t taken;
    uint64_t not_taken;
} TraceStats;

typedef struct {
    const char *name;
    uint64_t correct;
    uint64_t incorrect;
} PredictorResult;

static void usage(const char *program) {
    printf("用法: %s [选项]\n", program);
    printf("  --trace 文件          分支序列文件（默认: build/btrace.txt）\n");
    printf("  --insts N             动态指令总数（默认读取 BTRACE 元数据）\n");
    printf("  --penalty N           每次误预测代价，单位为周期（默认: 2）\n");
    printf("  --width N             理想发射宽度（默认: 1）\n");
}

static bool parse_u64(const char *text, uint64_t *value) {
    char *end = NULL;
    errno = 0;
    unsigned long long parsed = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0') {
        return false;
    }
    *value = (uint64_t)parsed;
    return true;
}

static bool parse_positive_double(const char *text, double *value) {
    char *end = NULL;
    errno = 0;
    double parsed = strtod(text, &end);
    if (errno != 0 || end == text || *end != '\0' || parsed <= 0) {
        return false;
    }
    *value = parsed;
    return true;
}

static bool default_trace_path(char *path, size_t size) {
    const char *home = getenv("NPC_HOME");
    int len = home != NULL
            ? snprintf(path, size, "%s/build/btrace.txt", home)
            : snprintf(path, size, "build/btrace.txt");
    return len > 0 && (size_t)len < size;
}

static bool parse_args(int argc, char **argv, Config *cfg,
                       char *default_path, size_t default_path_size) {
    *cfg = (Config){
        .trace_path = NULL,
        .instructions = 0,
        .has_instructions = false,
        .penalty = 2.0,
        .issue_width = 1.0,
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
        } else if (strcmp(arg, "--insts") == 0) {
            if (!parse_u64(value, &cfg->instructions)) return false;
            cfg->has_instructions = true;
        } else if (strcmp(arg, "--penalty") == 0) {
            if (!parse_positive_double(value, &cfg->penalty)) return false;
        } else if (strcmp(arg, "--width") == 0) {
            if (!parse_positive_double(value, &cfg->issue_width)) return false;
        } else {
            fprintf(stderr, "未知选项: %s\n", arg);
            return false;
        }
    }

    if (cfg->trace_path == NULL) {
        if (!default_trace_path(default_path, default_path_size)) {
            fprintf(stderr, "默认 BTRACE 路径过长\n");
            return false;
        }
        cfg->trace_path = default_path;
    }

    return true;
}

static bool load_trace(const char *path, TraceStats *stats,
                       PredictorResult *results) {
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        fprintf(stderr, "无法打开 BTRACE 文件: %s\n", path);
        return false;
    }

    char line[256];
    uint64_t invalid_records = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        char *cursor = line;
        while (*cursor == ' ' || *cursor == '\t') cursor++;
        if (*cursor == '\0' || *cursor == '\n' || *cursor == '#') {
            uint64_t value;
            if (sscanf(cursor, "# total_instructions %" SCNu64, &value) == 1) {
                stats->instructions = value;
            }
            continue;
        }

        if (strncmp(cursor, "BTRACE", 6) == 0) {
            cursor += 6;
        }

        unsigned pc, inst, next_pc;
        int taken;
        if (sscanf(cursor, "%x %x %x %d", &pc, &inst, &next_pc, &taken) != 4 ||
            (inst & 0x7f) != 0x63 || (taken != 0 && taken != 1)) {
            invalid_records++;
            continue;
        }

        (void)next_pc;
        stats->branches++;
        if (taken) {
            stats->taken++;
        } else {
            stats->not_taken++;
        }

        results[0].correct += !taken;
        results[1].correct += taken;
        bool btfn_prediction = (inst >> 31) & 1u;
        results[2].correct += (btfn_prediction == (bool)taken);
    }

    fclose(fp);
    if (invalid_records != 0) {
        fprintf(stderr, "忽略 %" PRIu64 " 条无效 BTRACE 记录\n",
                invalid_records);
    }
    for (int i = 0; i < 3; i++) {
        results[i].incorrect = stats->branches - results[i].correct;
    }
    return true;
}

int main(int argc, char **argv) {
    Config cfg;
    char default_path[4096];
    if (!parse_args(argc, argv, &cfg, default_path, sizeof(default_path))) {
        usage(argv[0]);
        return 1;
    }

    TraceStats stats = {0};
    PredictorResult results[3] = {
        [0] = {.name = "总是不跳转"},
        [1] = {.name = "总是跳转"},
        [2] = {.name = "BTFN"},
    };

    if (!load_trace(cfg.trace_path, &stats, results)) {
        return 1;
    }
    if (!cfg.has_instructions) {
        cfg.instructions = stats.instructions;
    }

    printf("分支序列文件: %s\n", cfg.trace_path);
    printf("动态分支总数: %" PRIu64 "\n", stats.branches);
    printf("跳转分支数:   %" PRIu64 "\n", stats.taken);
    printf("不跳转分支数: %" PRIu64 "\n", stats.not_taken);

    if (cfg.instructions != 0 && stats.branches != 0) {
        printf("动态指令总数: %" PRIu64 "\n", cfg.instructions);
        printf("平均每 %.4f 条指令包含一条分支\n",
               (double)cfg.instructions / stats.branches);
    }

    printf("\n静态预测准确率\n");
    printf("+----------------+------------+------------+------------+\n");
    printf("| 预测算法       | 正确次数   | 错误次数   | 准确率     |\n");
    printf("+----------------+------------+------------+------------+\n");
    for (int i = 0; i < 3; i++) {
        double accuracy = stats.branches == 0
                        ? 0.0
                        : 100.0 * results[i].correct / stats.branches;
        printf("| %-14s | %10" PRIu64 " | %10" PRIu64 " | %8.4f%% |\n",
               results[i].name, results[i].correct,
               results[i].incorrect, accuracy);
    }
    printf("+----------------+------------+------------+------------+\n");

    if (cfg.instructions == 0) {
        printf("\n缺少动态指令数，跳过性能估算。\n");
        return 0;
    }

    double ideal_cycles = cfg.instructions / cfg.issue_width;
    double nt_cycles = ideal_cycles + results[0].incorrect * cfg.penalty;

    printf("\n理想性能估算\n");
    printf("假设: 发射宽度=%.4f, 每次误预测代价=%.4f 周期，"
           "无其他结构/数据/访存冒险\n", cfg.issue_width, cfg.penalty);
    printf("+----------------+------------+------------+------------+\n");
    printf("| 预测算法       | 周期数     | IPC        | 相对NT加速 |\n");
    printf("+----------------+------------+------------+------------+\n");
    for (int i = 0; i < 3; i++) {
        double cycles = ideal_cycles + results[i].incorrect * cfg.penalty;
        double ipc = cfg.instructions / cycles;
        double speedup = nt_cycles / cycles;
        printf("| %-14s | %10.2f | %10.6f | %9.4fx |\n",
               results[i].name, cycles, ipc, speedup);
    }
    printf("+----------------+------------+------------+------------+\n");
    return 0;
}
