#include "npc.h"

#ifdef CONFIG_BTRACE
#include <limits.h>

static FILE *btrace_fp = NULL;
static uint64_t btrace_total_instructions = 0;
static uint64_t btrace_total_branches = 0;

void btrace_init() {
    const char *npc_home = getenv("NPC_HOME");
    char path[PATH_MAX];

    if (npc_home != NULL) {
        snprintf(path, sizeof(path), "%s/build/btrace.txt", npc_home);
    } else {
        snprintf(path, sizeof(path), "build/btrace.txt");
    }

    btrace_fp = fopen(path, "w");
    if (btrace_fp == NULL) {
        fprintf(stderr, "Cannot open branch trace file: %s\n", path);
        exit(1);
    }

    fprintf(btrace_fp,
            "# NPC_BTRACE 1\n"
            "# format: pc instruction actual_next_pc taken\n");
}

void btrace_sample(Vysyx_25110284* top) {
    if (top->reset || !NPC_OBS(inst_valid)) {
        return;
    }

    btrace_total_instructions++;

    uint32_t inst = NPC_OBS(inst);
    if ((inst & 0x7f) != 0x63) {
        return;
    }

    uint32_t pc = NPC_OBS(pc);
    uint32_t next_pc = NPC_OBS(next_pc);
    bool taken = (next_pc != pc + 4);

    fprintf(btrace_fp, "0x%08x 0x%08x 0x%08x %u\n",
            pc, inst, next_pc, taken ? 1u : 0u);
    btrace_total_branches++;
}

void btrace_close() {
    if (btrace_fp == NULL) {
        return;
    }

    fprintf(btrace_fp,
            "# total_instructions %llu\n"
            "# total_branches %llu\n",
            (unsigned long long)btrace_total_instructions,
            (unsigned long long)btrace_total_branches);
    fclose(btrace_fp);
    btrace_fp = NULL;
}
#endif
