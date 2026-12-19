#include "npc.h"

#ifdef CONFIG_STATISTICS

#define ANSI_FG_CYAN   "\033[1;36m"
#define ANSI_FG_YELLOW "\033[1;33m"
#define ANSI_FG_GREEN  "\033[1;32m"
#define ANSI_FG_BLUE   "\033[1;34m"
#define ANSI_FG_MAGENTA "\033[1;35m"
#define ANSI_FG_WHITE  "\033[1;37m"
#define ANSI_NONE      "\033[0m"

enum InstClass {
    CLASS_COMPUTE,
    CLASS_LOAD,
    CLASS_STORE,
    CLASS_BRANCH,
    CLASS_JUMP,
    CLASS_CSR,
    CLASS_SYSTEM,
    CLASS_ILLEGAL,
    CLASS_COUNT,
};

StatisticsData statistics_data = {};

static bool lsu_tracking = false;
static bool lsu_tracking_store = false;
static uint64_t lsu_start_cycle = 0;
static const char *table_color = ANSI_NONE;

static bool is_compute_inst(uint32_t inst) {
    uint32_t opcode = inst & 0x7f;
    return opcode == 0x13 ||  // OP-IMM
           opcode == 0x17 ||  // AUIPC
           opcode == 0x33 ||  // OP
           opcode == 0x37;    // LUI
}

static void snapshot_stage_stats(Vysyx_25110284 *top) {
    statistics_data.stage_no_send[STAGE_IF][STAGE_NO_INPUT] =
        NPC_OBS(STA_if_stats_no_input);
    statistics_data.stage_no_send[STAGE_IF][STAGE_REDIRECT] =
        NPC_OBS(STA_if_stats_redirect);
    statistics_data.stage_no_send[STAGE_IF][STAGE_EXCEPTION] =
        NPC_OBS(STA_if_stats_exception);
    statistics_data.stage_no_send[STAGE_IF][STAGE_HAZARD] =
        NPC_OBS(STA_if_stats_hazard);
    statistics_data.stage_no_send[STAGE_IF][STAGE_DOWNSTREAM] =
        NPC_OBS(STA_if_stats_downstream);
    statistics_data.stage_no_send[STAGE_IF][STAGE_MEMORY] =
        NPC_OBS(STA_if_stats_memory);
    statistics_data.stage_no_send[STAGE_IF][STAGE_OTHER] =
        NPC_OBS(STA_if_stats_other);

    statistics_data.stage_no_send[STAGE_ID][STAGE_NO_INPUT] =
        NPC_OBS(STA_id_stats_no_input);
    statistics_data.stage_no_send[STAGE_ID][STAGE_REDIRECT] =
        NPC_OBS(STA_id_stats_redirect);
    statistics_data.stage_no_send[STAGE_ID][STAGE_EXCEPTION] =
        NPC_OBS(STA_id_stats_exception);
    statistics_data.stage_no_send[STAGE_ID][STAGE_HAZARD] =
        NPC_OBS(STA_id_stats_hazard);
    statistics_data.stage_no_send[STAGE_ID][STAGE_DOWNSTREAM] =
        NPC_OBS(STA_id_stats_downstream);
    statistics_data.stage_no_send[STAGE_ID][STAGE_MEMORY] =
        NPC_OBS(STA_id_stats_memory);
    statistics_data.stage_no_send[STAGE_ID][STAGE_OTHER] =
        NPC_OBS(STA_id_stats_other);

    statistics_data.stage_no_send[STAGE_EX][STAGE_NO_INPUT] =
        NPC_OBS(STA_ex_stats_no_input);
    statistics_data.stage_no_send[STAGE_EX][STAGE_REDIRECT] =
        NPC_OBS(STA_ex_stats_redirect);
    statistics_data.stage_no_send[STAGE_EX][STAGE_EXCEPTION] =
        NPC_OBS(STA_ex_stats_exception);
    statistics_data.stage_no_send[STAGE_EX][STAGE_HAZARD] =
        NPC_OBS(STA_ex_stats_hazard);
    statistics_data.stage_no_send[STAGE_EX][STAGE_DOWNSTREAM] =
        NPC_OBS(STA_ex_stats_downstream);
    statistics_data.stage_no_send[STAGE_EX][STAGE_MEMORY] =
        NPC_OBS(STA_ex_stats_memory);
    statistics_data.stage_no_send[STAGE_EX][STAGE_OTHER] =
        NPC_OBS(STA_ex_stats_other);

    statistics_data.stage_no_send[STAGE_LS][STAGE_NO_INPUT] =
        NPC_OBS(STA_ls_stats_no_input);
    statistics_data.stage_no_send[STAGE_LS][STAGE_REDIRECT] =
        NPC_OBS(STA_ls_stats_redirect);
    statistics_data.stage_no_send[STAGE_LS][STAGE_EXCEPTION] =
        NPC_OBS(STA_ls_stats_exception);
    statistics_data.stage_no_send[STAGE_LS][STAGE_HAZARD] =
        NPC_OBS(STA_ls_stats_hazard);
    statistics_data.stage_no_send[STAGE_LS][STAGE_DOWNSTREAM] =
        NPC_OBS(STA_ls_stats_downstream);
    statistics_data.stage_no_send[STAGE_LS][STAGE_MEMORY] =
        NPC_OBS(STA_ls_stats_memory);
    statistics_data.stage_no_send[STAGE_LS][STAGE_OTHER] =
        NPC_OBS(STA_ls_stats_other);
}

static InstClass classify_inst(Vysyx_25110284 *top) {
    if (NPC_OBS(illegal_inst)) return CLASS_ILLEGAL;

    uint32_t inst = NPC_OBS(inst);
    uint32_t opcode = inst & 0x7f;
    uint32_t funct3 = (inst >> 12) & 0x7;

    if (is_compute_inst(inst)) return CLASS_COMPUTE;
    if (opcode == 0x03) return CLASS_LOAD;
    if (opcode == 0x23) return CLASS_STORE;
    if (opcode == 0x63) return CLASS_BRANCH;
    if (opcode == 0x67 || opcode == 0x6f) return CLASS_JUMP;
    if (opcode == 0x73 && (funct3 == 1 || funct3 == 2)) return CLASS_CSR;
    if (opcode == 0x73 && funct3 == 0) return CLASS_SYSTEM;
    if (opcode == 0x0f && funct3 == 1) return CLASS_SYSTEM;
    return CLASS_ILLEGAL;
}

static void increment_class_count(InstClass cls) {
    switch (cls) {
    case CLASS_COMPUTE: statistics_data.compute++; break;
    case CLASS_LOAD:    statistics_data.load++;    break;
    case CLASS_STORE:   statistics_data.store++;   break;
    case CLASS_BRANCH:  statistics_data.branch++;  break;
    case CLASS_JUMP:    statistics_data.jump++;    break;
    case CLASS_CSR:     statistics_data.csr++;     break;
    case CLASS_SYSTEM:  statistics_data.system++;  break;
    case CLASS_ILLEGAL: statistics_data.illegal++; break;
    default: break;
    }
}

void statistics_sample(Vysyx_25110284 *top) {
    uint64_t current_cycle = total_exec_cycles + 1;

    snapshot_stage_stats(top);

    switch (NPC_OBS(STA_ifu_cache_result)) {
    case IFU_CACHE_HIT:    statistics_data.icache_hit++;    break;
    case IFU_CACHE_MISS:   statistics_data.icache_miss++;   break;
    case IFU_CACHE_BYPASS: statistics_data.icache_bypass++; break;
    default: break;
    }
    if (NPC_OBS(STA_ifu_miss_wait)) statistics_data.icache_miss_wait_cycles++;

    if (NPC_OBS(inst_valid)) {
        InstClass current_class = classify_inst(top);
        uint64_t fetch_cycle = NPC_OBS(commit_fetch_cycle);
        uint64_t instruction_cycles =
            current_cycle >= fetch_cycle
                ? current_cycle - fetch_cycle + 1
                : 1;

        statistics_data.committed++;
        increment_class_count(current_class);
        if ((current_class == CLASS_BRANCH || current_class == CLASS_JUMP) &&
            !NPC_OBS(exception_valid)) {
            statistics_data.bpu.sample(NPC_OBS(inst), NPC_OBS(STA_bpu_redirect_wb));
        }
        statistics_data.category_cycles[current_class] += instruction_cycles;
    }

    if (!lsu_tracking && NPC_OBS(STA_lsu_stalled)) {
        lsu_tracking = true;
        lsu_tracking_store =
            NPC_OBS(STA_lsu_access_type) == LSU_ACCESS_STORE;
        lsu_start_cycle = current_cycle;
    }

    if (lsu_tracking &&
        NPC_OBS(STA_lsu_complete) != LSU_ACCESS_NONE) {
        uint64_t latency = current_cycle - lsu_start_cycle + 1;
        if (lsu_tracking_store) {
            statistics_data.lsu_store_latency += latency;
        } else {
            statistics_data.lsu_load_latency += latency;
        }
        lsu_tracking = false;
    }
}

static int display_width(const char *text) {
    int width = 0;
    const unsigned char *p = (const unsigned char *)text;
    while (*p != '\0') {
        if (*p < 0x80) {
            width++;
            p++;
        } else if ((*p & 0xe0) == 0xc0) {
            width++;
            p += 2;
        } else if ((*p & 0xf0) == 0xe0) {
            width += 2;
            p += 3;
        } else {
            width += 2;
            p += 4;
        }
    }
    return width;
}

static void print_field(const char *text, int width, bool right_align) {
    int padding = width - display_width(text);
    if (right_align) {
        for (int i = 0; i < padding; i++) putchar(' ');
        fputs(text, stdout);
    } else {
        fputs(text, stdout);
        for (int i = 0; i < padding; i++) putchar(' ');
    }
}

static void print_table_rule(const int *widths, int columns) {
    printf("%s+", table_color);
    for (int col = 0; col < columns; col++) {
        for (int i = 0; i < widths[col] + 2; i++) putchar('-');
        putchar('+');
    }
    printf(ANSI_NONE "\n");
}

static void print_table_row(const char **cells, const int *widths,
                            const bool *right_align, int columns) {
    printf("%s|", table_color);
    for (int col = 0; col < columns; col++) {
        putchar(' ');
        print_field(cells[col], widths[col], right_align[col]);
        printf(" |");
    }
    printf(ANSI_NONE "\n");
}

static void print_table_header(const char *title, const char **headers,
                               const int *widths, int columns,
                               const char *color) {
    table_color = color;
    static bool prefix_printed = false;
    if (!prefix_printed) {
        printf("%s[statistics] %s\n" ANSI_NONE, color, title);
        prefix_printed = true;
    } else {
        printf("%s%s\n" ANSI_NONE, color, title);
    }
    print_table_rule(widths, columns);
    bool right_align[16] = {};
    print_table_row(headers, widths, right_align, columns);
    print_table_rule(widths, columns);
}

static void print_stage_reason(const char *label, uint64_t value,
                               uint64_t total) {
    static const int widths[] = {14, 10, 10};
    static const bool right_align[] = {false, true, true};
    char value_text[32];
    char ratio_text[32];
    double ratio = total == 0 ? 0.0 : 100.0 * value / total;
    snprintf(value_text, sizeof(value_text), "%llu",
             (unsigned long long)value);
    snprintf(ratio_text, sizeof(ratio_text), "%.2f%%", ratio);
    const char *cells[] = {label, value_text, ratio_text};
    print_table_row(cells, widths, right_align, 3);
}

static void print_stage_stats(const char *title, StageIndex stage) {
    static const int widths[] = {14, 10, 10};
    const char *headers[] = {"结果", "周期数", "占执行周期"};
    uint64_t total = total_exec_cycles;
    print_table_header(title, headers, widths, 3, ANSI_FG_BLUE);
    if (stage != STAGE_IF)
        print_stage_reason("无输入",
                           statistics_data.stage_no_send[stage][STAGE_NO_INPUT],
                           total);
    const char *reason_labels[] = {
        "重定向", "异常", "冒险", "下游忙",
        stage == STAGE_IF ? "等 cache" : "等内存",
        "其他"
    };
    StageNoSendReason reasons[] = {
        STAGE_REDIRECT, STAGE_EXCEPTION, STAGE_HAZARD,
        STAGE_DOWNSTREAM, STAGE_MEMORY, STAGE_OTHER
    };
    uint64_t no_send = 0;
    for (int i = 0; i < 6; i++) {
        uint64_t value = statistics_data.stage_no_send[stage][reasons[i]];
        no_send += value;
        if (value != 0)
            print_stage_reason(reason_labels[i], value, total);
    }
    no_send += statistics_data.stage_no_send[stage][STAGE_NO_INPUT];
    print_stage_reason("未发送合计", no_send, total);
    print_table_rule(widths, 3);
}

static void print_category(const char *label, uint64_t count,
                           uint64_t cycles) {
    static const int widths[] = {10, 10, 8, 8};
    static const bool right_align[] = {false, true, true, true};
    char count_text[32];
    char ratio_text[32];
    char average_text[32];
    double ratio = statistics_data.committed == 0
                 ? 0.0
                 : 100.0 * count / statistics_data.committed;
    double average = count == 0 ? 0.0 : (double)cycles / count;
    snprintf(count_text, sizeof(count_text), "%llu",
             (unsigned long long)count);
    snprintf(ratio_text, sizeof(ratio_text), "%.2f%%", ratio);
    snprintf(average_text, sizeof(average_text), "%.2f", average);
    const char *cells[] = {label, count_text, ratio_text, average_text};
    print_table_row(cells, widths, right_align, 4);
}

static const int bpu_widths[] = {8, 10, 10, 10, 9, 9};

static void print_bpu_row(const char *label, BpuCounts counts) {
    static const bool right_align[] = {false, true, true, true, true, true};
    uint64_t total = counts.correct + counts.wrong;
    char count_text[32], correct_text[32], wrong_text[32];
    char correct_rate[16] = "-", wrong_rate[16] = "-";

    snprintf(count_text, sizeof(count_text), "%llu",
             (unsigned long long)total);
    snprintf(correct_text, sizeof(correct_text), "%llu",
             (unsigned long long)counts.correct);
    snprintf(wrong_text, sizeof(wrong_text), "%llu",
             (unsigned long long)counts.wrong);
    if (total != 0) {
        snprintf(correct_rate, sizeof(correct_rate), "%.2f%%",
                 100.0 * counts.correct / total);
        snprintf(wrong_rate, sizeof(wrong_rate), "%.2f%%",
                 100.0 * counts.wrong / total);
    }
    const char *cells[] = {
        label, count_text, correct_text, wrong_text, correct_rate, wrong_rate
    };
    print_table_row(cells, bpu_widths, right_align, 6);
}

void statistics(void) {
    uint64_t decoded =
        statistics_data.compute + statistics_data.load + statistics_data.store +
        statistics_data.branch + statistics_data.jump + statistics_data.csr +
        statistics_data.system + statistics_data.illegal;

    double ipc = total_exec_cycles == 0
               ? 0.0
               : (double)statistics_data.committed / (double)total_exec_cycles;

    static const int overview_widths[] = {12, 12};
    static const int lsu_widths[] = {6, 10};
    static const int category_widths[] = {10, 10, 8, 8};
    static const bool overview_right[] = {false, true};
    static const bool lsu_right[] = {false, true};
    static const bool category_right[] = {false, true, true, true};
    char buffer[32];

    const char *overview_headers[] = {"指标", "数值"};
    print_table_header("总体统计", overview_headers,
                       overview_widths, 2, ANSI_FG_YELLOW);
    const char *committed_row[] = {
        "提交指令总数",
        (snprintf(buffer, sizeof(buffer), "%llu",
                  (unsigned long long)statistics_data.committed), buffer)
    };
    print_table_row(committed_row, overview_widths, overview_right, 2);
    const char *cycle_row[] = {
        "执行周期总数",
        (snprintf(buffer, sizeof(buffer), "%llu",
                  (unsigned long long)total_exec_cycles), buffer)
    };
    print_table_row(cycle_row, overview_widths, overview_right, 2);
    const char *ipc_row[] = {
        "IPC",
        (snprintf(buffer, sizeof(buffer), "%.6f", ipc), buffer)
    };
    print_table_row(ipc_row, overview_widths, overview_right, 2);
    print_table_rule(overview_widths, 2);

    print_stage_stats("IF 级向下游发送统计", STAGE_IF);
    print_stage_stats("ID 级向下游发送统计", STAGE_ID);
    print_stage_stats("EX 级向下游发送统计", STAGE_EX);
    print_stage_stats("LS 级向下游发送统计", STAGE_LS);

    uint64_t icache_requests =
        statistics_data.icache_hit + statistics_data.icache_miss +
        statistics_data.icache_bypass;
    uint64_t icache_cacheable_requests =
        statistics_data.icache_hit + statistics_data.icache_miss;
    double icache_hit_rate = icache_requests == 0
                           ? 0.0
                           : 100.0 * statistics_data.icache_hit /
                             icache_requests;
    double icache_miss_rate = icache_requests == 0
                            ? 0.0
                            : 100.0 * statistics_data.icache_miss /
                              icache_requests;
    double icache_cacheable_hit_rate =
        icache_cacheable_requests == 0
        ? 0.0
        : (double)statistics_data.icache_hit /
          icache_cacheable_requests;
    double icache_average_miss_penalty =
        statistics_data.icache_miss == 0
        ? 0.0
        : (double)statistics_data.icache_miss_wait_cycles /
          statistics_data.icache_miss;
    double icache_tmt_ratio =
        total_exec_cycles == 0
        ? 0.0
        : 100.0 * statistics_data.icache_miss_wait_cycles /
          total_exec_cycles;
    double icache_amat =
        1.0 + (1.0 - icache_cacheable_hit_rate) *
              icache_average_miss_penalty;

    static const int icache_widths[] = {17, 10, 10};
    static const bool icache_right[] = {false, true, true};
    const char *icache_headers[] = {"指标", "数值", "占比"};
    print_table_header("ICache 统计", icache_headers, icache_widths, 3,
                       ANSI_FG_CYAN);
    char icache_count_text[32];
    char icache_ratio_text[32];
    char icache_value_text[32];
    const char *hit_row[] = {
        "命中",
        (snprintf(icache_count_text, sizeof(icache_count_text), "%llu",
                  (unsigned long long)statistics_data.icache_hit),
         icache_count_text),
        (snprintf(icache_ratio_text, sizeof(icache_ratio_text), "%.2f%%",
                  icache_hit_rate),
         icache_ratio_text)
    };
    print_table_row(hit_row, icache_widths, icache_right, 3);
    const char *miss_row[] = {
        "未命中",
        (snprintf(icache_count_text, sizeof(icache_count_text), "%llu",
                  (unsigned long long)statistics_data.icache_miss),
         icache_count_text),
        (snprintf(icache_ratio_text, sizeof(icache_ratio_text), "%.2f%%",
                  icache_miss_rate),
         icache_ratio_text)
    };
    print_table_row(miss_row, icache_widths, icache_right, 3);
    if (statistics_data.icache_bypass != 0) {
        const char *bypass_row[] = {
            "绕过",
            (snprintf(icache_count_text, sizeof(icache_count_text), "%llu",
                      (unsigned long long)statistics_data.icache_bypass),
             icache_count_text),
            (snprintf(icache_ratio_text, sizeof(icache_ratio_text), "%.2f%%",
                      icache_requests == 0 ? 0.0 :
                      100.0 * statistics_data.icache_bypass / icache_requests),
             icache_ratio_text)
        };
        print_table_row(bypass_row, icache_widths, icache_right, 3);
        const char *cacheable_hit_rate_row[] = {
            "可缓存请求命中率",
            (snprintf(icache_value_text, sizeof(icache_value_text), "%.2f%%",
                      100.0 * icache_cacheable_hit_rate), icache_value_text),
            "-"
        };
        print_table_row(cacheable_hit_rate_row, icache_widths, icache_right, 3);
    }
    const char *miss_time_row[] = {
        "总缺失时间（TMT）",
        (snprintf(icache_value_text, sizeof(icache_value_text), "%llu 周期",
                  (unsigned long long)statistics_data.icache_miss_wait_cycles),
         icache_value_text),
        (snprintf(icache_ratio_text, sizeof(icache_ratio_text), "%.2f%%",
                  icache_tmt_ratio), icache_ratio_text)
    };
    print_table_row(miss_time_row, icache_widths, icache_right, 3);
    const char *miss_penalty_row[] = {
        "平均缺失代价",
        (snprintf(icache_value_text, sizeof(icache_value_text), "%.2f 周期",
                  icache_average_miss_penalty), icache_value_text),
        "-"
    };
    print_table_row(miss_penalty_row, icache_widths, icache_right, 3);
    const char *amat_row[] = {
        "AMAT",
        (snprintf(icache_value_text, sizeof(icache_value_text), "%.2f 周期",
                  icache_amat), icache_value_text),
        "-"
    };
    print_table_row(amat_row, icache_widths, icache_right, 3);
    print_table_rule(icache_widths, 3);

    const BpuStats &bpu = statistics_data.bpu;
    const char *bpu_headers[] = {
        "类型", "次数", "正确", "错误", "正确率", "错误率"
    };
    print_table_header("BPU 统计", bpu_headers, bpu_widths, 6,
                       ANSI_FG_MAGENTA);
    print_bpu_row("总计", {
        bpu.branch.correct + bpu.jal.correct + bpu.jalr.correct,
        bpu.branch.wrong + bpu.jal.wrong + bpu.jalr.wrong
    });
    print_bpu_row("条件分支", bpu.branch);
    print_bpu_row("JAL", bpu.jal);
    print_bpu_row("JALR", bpu.jalr);
    print_table_rule(bpu_widths, 6);

    double average_load = statistics_data.load == 0
                        ? 0.0
                        : (double)statistics_data.lsu_load_latency /
                          statistics_data.load;
    double average_store = statistics_data.store == 0
                         ? 0.0
                         : (double)statistics_data.lsu_store_latency /
                           statistics_data.store;
    uint64_t memory_insts = statistics_data.load + statistics_data.store;
    double average_lsu = memory_insts == 0
                       ? 0.0
                       : (double)(statistics_data.lsu_load_latency +
                                  statistics_data.lsu_store_latency) /
                         memory_insts;

    const char *lsu_headers[] = {"类型", "平均延迟"};
    print_table_header("LSU 访存统计", lsu_headers, lsu_widths, 2,
                       ANSI_FG_GREEN);
    char load_average_text[32];
    snprintf(load_average_text, sizeof(load_average_text), "%.2f",
             average_load);
    const char *load_row[] = {
        "load",
        load_average_text
    };
    print_table_row(load_row, lsu_widths, lsu_right, 2);
    char store_average_text[32];
    snprintf(store_average_text, sizeof(store_average_text), "%.2f",
             average_store);
    const char *store_row[] = {
        "store",
        store_average_text
    };
    print_table_row(store_row, lsu_widths, lsu_right, 2);
    char total_average_text[32];
    snprintf(total_average_text, sizeof(total_average_text), "%.2f",
             average_lsu);
    const char *lsu_total_row[] = {
        "合计",
        total_average_text
    };
    print_table_row(lsu_total_row, lsu_widths, lsu_right, 2);
    print_table_rule(lsu_widths, 2);

    const char *category_headers[] = {
        "类别", "指令数", "占比", "平均周期"
    };
    print_table_header("指令类别统计", category_headers,
                       category_widths, 4, ANSI_FG_WHITE);
    if (statistics_data.compute != 0)
        print_category("计算类指令", statistics_data.compute,
                       statistics_data.category_cycles[CLASS_COMPUTE]);
    if (statistics_data.load != 0)
        print_category("载入指令", statistics_data.load,
                       statistics_data.category_cycles[CLASS_LOAD]);
    if (statistics_data.store != 0)
        print_category("存储指令", statistics_data.store,
                       statistics_data.category_cycles[CLASS_STORE]);
    if (statistics_data.branch != 0)
        print_category("分支指令", statistics_data.branch,
                       statistics_data.category_cycles[CLASS_BRANCH]);
    if (statistics_data.jump != 0)
        print_category("跳转指令", statistics_data.jump,
                       statistics_data.category_cycles[CLASS_JUMP]);
    if (statistics_data.csr != 0)
        print_category("CSR 指令", statistics_data.csr,
                       statistics_data.category_cycles[CLASS_CSR]);
    if (statistics_data.system != 0)
        print_category("系统指令", statistics_data.system,
                       statistics_data.category_cycles[CLASS_SYSTEM]);
    print_table_rule(category_widths, 4);

    if (decoded != statistics_data.committed) {
        printf("\033[1;31m一致性检查失败："
               "分类总数=%llu，提交总数=%llu\033[0m\n",
               (unsigned long long)decoded,
               (unsigned long long)statistics_data.committed);
    }
}

#endif
