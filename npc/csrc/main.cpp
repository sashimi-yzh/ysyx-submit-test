#include "npc.h"
#include <limits.h>

Vysyx_25110284* g_top = NULL;
#ifdef CONFIG_FST_WAVE
VerilatedFstC* tfp = NULL;
uint64_t sim_time = 0;
#endif
long img_size = 0;
bool is_skip_difftest = false;
NPCState npc_state = { .state = NPC_STOP };

const char *npc_logo =
"\n"
"██████╗ ██╗███████╗ ██████╗██╗   ██╗      ███╗   ██╗██████╗  ██████╗\n"
"██╔══██╗██║██╔════╝██╔════╝██║   ██║      ████╗  ██║██╔══██╗██╔════╝\n"
"██████╔╝██║███████╗██║     ██║   ██║█████╗██╔██╗ ██║██████╔╝██║  \n"
"██╔══██╗██║╚════██║██║     ╚██╗ ██╔╝╚════╝██║╚██╗██║██╔═══╝ ██║ \n"
"██║  ██║██║███████║╚██████╗ ╚████╔╝       ██║ ╚████║██║     ╚██████╗\n"
"╚═╝  ╚═╝╚═╝╚══════╝ ╚═════╝  ╚═══╝        ╚═╝  ╚═══╝╚═╝      ╚═════╝";

static void welcome() {
    printf("\033[1;5;36m%s\033[0m\n", npc_logo);
    printf("Welcome to \033[33;41mysyx\033[0m-npc!\n");
}

int main(int argc, char** argv) {

    boot_time_us = get_time_us();

    Verilated::commandArgs(argc, argv);

    char *bin_file = NULL;
    char *elf_file = NULL;
    char *diff_so_file = NULL;
    init_disasm();

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--diff") == 0 && i + 1 < argc) {
            diff_so_file = argv[++i];
        }
        else if (strstr(argv[i], ".bin")) {
            bin_file = argv[i];
        }
        else if (strstr(argv[i], ".elf")) {
            elf_file = argv[i];
        }
    }

    if (bin_file != NULL) {
        img_size=load_binary(bin_file);
    } else {
        printf("Error: bin file is required!\n");
        return -1;
    }
#ifdef CONFIG_PC_TRACE
    pctrace_init();
#endif
#ifdef CONFIG_BTRACE
    btrace_init();
#endif

#ifdef CONFIG_FST_WAVE
    Verilated::traceEverOn(true);
#endif
    Vysyx_25110284* top = new Vysyx_25110284();
    g_top = top;

#ifdef CONFIG_FST_WAVE
    tfp = new VerilatedFstC();
    top->trace(tfp, 99);
    const char *npc_home = getenv("NPC_HOME");
    assert(npc_home != NULL);
    char wave_path[PATH_MAX];
    int path_len = snprintf(wave_path, sizeof(wave_path), "%s/build/wave.fst", npc_home);
    assert(path_len > 0 && path_len < (int)sizeof(wave_path));
    tfp->open(wave_path);
#endif

    npc_state.state = NPC_STOP;
    reset(top);
    welcome();
    printf("\033[1;32mNPC Reset Finished.\033[0m\n");

#ifdef CONFIG_FTRACE
    if (elf_file != NULL) {
        init_ftrace(elf_file);
    } else {
        printf("\033[1;33m[ftrace] Warning: No ELF file provided, ftrace disabled.\033[0m\n");
    }
#endif

#ifdef CONFIG_DIFFTEST
    if (diff_so_file != NULL) {
        init_difftest(diff_so_file, img_size);
    }
#endif

#ifdef CONFIG_DEVICE
    init_device();
#endif
#ifdef CONFIG_BATCH
    execute_n_times(top,-1);
#else
    sdb_mainloop();
#endif
#ifdef CONFIG_STATISTICS
    statistics();
#endif
    int ret = (npc_state.state == NPC_END && npc_state.halt_ret == 0) ? 0 : 1;

#ifdef CONFIG_FST_WAVE
    tfp->close();
    delete tfp;
#endif
    delete top;
#ifdef CONFIG_PC_TRACE
    pctrace_close();
#endif
#ifdef CONFIG_BTRACE
    btrace_close();
#endif
    return ret;
}
