#include "npc.h"

#ifdef CONFIG_PC_TRACE
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

static FILE *pc_trace_fp = NULL;

void pctrace_init() {
    const char *npc_home = getenv("NPC_HOME");
    char path[PATH_MAX];
    if (npc_home != NULL) {
        snprintf(path, sizeof(path), "%s/build/pc.trace", npc_home);
    } else {
        snprintf(path, sizeof(path), "build/pc.trace");
    }

    pc_trace_fp = fopen(path, "w");
    if (pc_trace_fp == NULL) {
        fprintf(stderr, "Cannot open PC trace file: %s\n", path);
        exit(1);
    }
}

void pctrace_record(uint32_t pc) {
    fprintf(pc_trace_fp, "%08x\n", pc);
}

void pctrace_close() {
    if (pc_trace_fp != NULL) {
        fclose(pc_trace_fp);
        pc_trace_fp = NULL;
    }
}
#endif
