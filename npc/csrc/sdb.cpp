#include "npc.h"

static int cmd_si(char *args) {
    if (npc_state.state == NPC_END || npc_state.state == NPC_ABORT) {
        printf("\033[1;33m[NPC] The simulation has already halted. Command ignored.\033[0m\n");
        return 0;
    }
    char *arg = strtok(NULL, " ");
    int n = (arg == NULL) ? 1 : atoi(arg);
    execute_n_times(g_top, n);
    return 0;
}

static int cmd_q(char *args) {
    return -1;
}

static int cmd_c(char *args) {
    if (npc_state.state == NPC_END || npc_state.state == NPC_ABORT) {
        printf("\033[1;33m[NPC] The simulation has already halted. Command ignored.\033[0m\n");
        return 0; 
    }
    execute_n_times(g_top, -1);
    return 0;
}

static int cmd_info(char *args) {
    isa_reg_display();
    return 0;
}

static int cmd_x(char *args) {
    char *arg_n = strtok(NULL, " ");
    char *arg_addr = strtok(NULL, " ");

    if (arg_n == NULL || arg_addr == NULL) {
        printf("Usage: x N ADDR\n");
        return 0;
    }

    int n = atoi(arg_n);
    uint32_t addr;
    if (sscanf(arg_addr, "%x", &addr) != 1) {
        printf("Invalid address: %s\n", arg_addr);
        return 0;
    }

    printf("Memory Scan at 0x%08x:\n", addr);
    for (int i = 0; i < n; i++) {
        uint32_t current_addr = addr + i * 4; 
        uint32_t data = (uint32_t)pmem_read_dpi(current_addr);

        printf("0x%08x:  0x%08x\n", current_addr, data);
    }
    return 0;
}

static struct {
    const char *name;
    const char *description;
    int (*handler) (char *);
} cmd_table [] = {
    { "q", "Exit NPC", cmd_q },
    { "si", "Step into the next instruction", cmd_si },
    { "c", "Continue execution", cmd_c },
    { "info", "Display register state",cmd_info},
    { "x", "scan memory",cmd_x},
};

#define NR_CMD (sizeof(cmd_table) / sizeof(cmd_table[0]))

void sdb_mainloop() {
    for (char *str; (str = readline("(npc) ")) != NULL; ) {
        add_history(str);
        char *cmd = strtok(str, " ");
        if (cmd == NULL) { free(str); continue; }
        //sdl_clear_event_queue();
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