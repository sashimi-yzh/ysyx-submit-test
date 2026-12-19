#include "soc.h"

// verilator 用 --public-flat-rw 编译的,
// 可以直接按层级名读 CPU 内部信号。
// 注意: 这些名字由 ysyxSoCFull.v 的层级结构决定, 重新生成后可能变化。
static uint32_t cpu_pc(VysyxSoCFull *top) {
    return top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__pc;
}

static uint32_t cpu_gpr(int index) {
    return g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__regfile_inst__DOT__rf[index];
}

static uint32_t cpu_csr_mstatus() {
    return g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__csr_inst__DOT__mstatus;
}

static uint32_t cpu_csr_mtvec() {
    return g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__csr_inst__DOT__mtvec;
}

static uint32_t cpu_csr_mepc() {
    return g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__csr_inst__DOT__mepc;
}

static uint32_t cpu_csr_mcause() {
    return g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__csr_inst__DOT__mcause;
}

static void soc_reg_display() {
    static const char *reg_name[16] = {
        "$0", "ra", "sp", "gp", "tp", "t0", "t1", "t2",
        "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5"
    };
    printf("\n--------------- SoC CPU Registers ---------------\n");
    for (int i = 0; i < 16; i++) {
        printf("%-3s: 0x%08x  ", reg_name[i], cpu_gpr(i));
        if ((i + 1) % 4 == 0) {
            printf("\n");
        }
    }
    printf("pc      : 0x%08x\n", cpu_pc(g_top));
    printf("mstatus : 0x%08x\n", cpu_csr_mstatus());
    printf("mtvec   : 0x%08x\n", cpu_csr_mtvec());
    printf("mepc    : 0x%08x\n", cpu_csr_mepc());
    printf("mcause  : 0x%08x\n", cpu_csr_mcause());
    printf("--------------------------------------------------\n");
}

static int cmd_q(char *args) {
    return -1;
}

static int cmd_si(char *args) {
    if (SoC_state.state == SoC_END || SoC_state.state == SoC_ABORT) {
        printf("\033[1;33m[soc] The simulation has already halted. Command ignored.\033[0m\n");
        return 0;
    }
    char *arg = strtok(NULL, " ");
    int n = (arg == NULL) ? 1 : atoi(arg);
    if (n <= 0) n = 1;

    SoC_state.state = SoC_RUNNING;
    for (int i = 0; i < n; i++) {
        uint32_t pc = cpu_pc(g_top);
        soc_tick(g_top);
        if (n <= 10) {
            printf("[soc] step %llu: PC [0x%08x -> 0x%08x]\n",
                   (unsigned long long)g_cycle, pc, cpu_pc(g_top));
        }
        if (SoC_state.state != SoC_RUNNING) break;
    }
    if (SoC_state.state == SoC_RUNNING) SoC_state.state = SoC_STOP;
    printf("[soc] cycle %llu, PC = 0x%08x\n",
           (unsigned long long)g_cycle, cpu_pc(g_top));
    return 0;
}

// c: 持续运行，直到 ebreak、Difftest 失败或用户关闭 NVBoard。
static int cmd_c(char *args) {
    if (SoC_state.state == SoC_END || SoC_state.state == SoC_ABORT) {
        printf("\033[1;33m[soc] The simulation has already halted. Command ignored.\033[0m\n");
        return 0;
    }
    soc_execute(g_top);
    return 0;
}

static int cmd_info(char *args) {
    soc_reg_display();
    return 0;
}

static struct {
    const char *name;
    const char *description;
    int (*handler)(char *);
} cmd_table[] = {
    { "q", "Exit NPC", cmd_q },
    { "si", "Step into the next instruction", cmd_si },
    { "c",  "Continue execution",             cmd_c  },
    { "info", "Display CPU registers",        cmd_info },
};

#define NR_CMD (sizeof(cmd_table) / sizeof(cmd_table[0]))

void sdb_mainloop() {
    for (char *str; (str = readline("(soc) ")) != NULL; ) {
        add_history(str);
        char *cmd = strtok(str, " ");
        if (cmd == NULL) { free(str); continue; }
        int i;
        for (i = 0; i < NR_CMD; i++) {
            if (strcmp(cmd, cmd_table[i].name) == 0) {
                if (cmd_table[i].handler(NULL) < 0) {
                    free(str);
                    return;
                }
                break;
            }
        }
        if (i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
        free(str);
    }
}
