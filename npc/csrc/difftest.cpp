#include <dlfcn.h>
#include <assert.h>
#include <stdio.h>
#include "npc.h"
#include "Vysyx_25110284___024root.h"

static bool difftest_read_inst(uint32_t pc, uint32_t &inst) {
    if (pc < PMEM_BASE || (pc - PMEM_BASE) / 4 >= pmem.size()) return false;
    inst = pmem[(pc - PMEM_BASE) / 4];
    return true;
}

#include "../include/difftest_check.h"

void difftest_skip_ref() {
    is_skip_difftest = true;
}

void (*ref_difftest_memcpy)(uint32_t addr, void *buf, size_t n, bool direction) = NULL;
void (*ref_difftest_regcpy)(void *dut, bool direction) = NULL;
void (*ref_difftest_exec)(uint64_t n) = NULL;
void (*ref_difftest_init)(int port) = NULL;

void npc_to_nemu_state(CPU_state *s) {
    s->pc = NPC_OBS(next_pc);
    for (int i = 0; i < 16; i++) {
        s->gpr[i] = g_top->rootp->ysyx_25110284__DOT__regfile_inst__DOT__rf[i];
    }
     s -> mstatus = g_top->rootp->ysyx_25110284__DOT__csr_inst__DOT__mstatus;
     s -> mtvec = g_top->rootp->ysyx_25110284__DOT__csr_inst__DOT__mtvec;
     s -> mepc = g_top->rootp->ysyx_25110284__DOT__csr_inst__DOT__mepc;
     s -> mcause = g_top->rootp->ysyx_25110284__DOT__csr_inst__DOT__mcause;
}

void init_difftest(char *ref_so_file, long img_size) {
    assert(ref_so_file != NULL);

    void *handle = dlopen(ref_so_file, RTLD_LAZY);
    if (!handle) {
        printf("Failed to load %s: %s\n", ref_so_file, dlerror());
        assert(0);
    }
    ref_difftest_memcpy = (void (*)(uint32_t, void*, size_t, bool))dlsym(handle, "difftest_memcpy");
    ref_difftest_regcpy = (void (*)(void*, bool))dlsym(handle, "difftest_regcpy");
    ref_difftest_exec   = (void (*)(uint64_t))dlsym(handle, "difftest_exec");
    ref_difftest_init   = (void (*)(int))dlsym(handle, "difftest_init");

    assert(ref_difftest_memcpy && ref_difftest_regcpy && ref_difftest_exec && ref_difftest_init);

    ref_difftest_init(0);

    ref_difftest_memcpy(0x80000000, pmem.data(), img_size, true);

    CPU_state cpu;
    npc_to_nemu_state(&cpu);
    cpu.pc = PMEM_BASE;
    ref_difftest_regcpy(&cpu, true);

    printf("\033[1;32m[Difftest] Initialized with %s\033[0m\n", ref_so_file);
}

void difftest(uint32_t dut_pc, uint32_t commit_inst) {
    CPU_state ref_regs;
    CPU_state dut_regs;

    if (is_skip_difftest) {
        npc_to_nemu_state(&dut_regs);
        dut_regs.pc = dut_pc;
        ref_difftest_regcpy(&dut_regs, true);
        is_skip_difftest = false;
        return;
    }
        ref_difftest_exec(1);
    ref_difftest_regcpy(&ref_regs, false);

    npc_to_nemu_state(&dut_regs);
    dut_regs.pc = dut_pc;

    if (!difftest_check_regs(commit_pc, commit_inst, ref_regs, dut_regs)) {
        npc_state.state = NPC_ABORT;
        npc_state.halt_pc = commit_pc;
    }
}
