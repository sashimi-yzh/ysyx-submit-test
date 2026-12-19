#include "npc.h"

uint32_t commit_pc = 0;

#ifdef CONFIG_DIFFTEST
static bool dev_access = false;

static inline bool difftest_memory_addr(uint32_t addr) {
    return addr >= PMEM_BASE &&
           (uint64_t)(addr - PMEM_BASE) <
               (uint64_t)pmem.size() * sizeof(pmem[0]);
}
#endif

uint64_t total_exec_cycles = 0;

void execute_once(Vysyx_25110284* top) {
    bool committing = NPC_OBS(inst_valid);
    uint32_t commit_pc_current = NPC_OBS(pc);
    uint32_t commit_next_pc_current = NPC_OBS(next_pc);
#ifdef CONFIG_DIFFTEST
    uint32_t commit_inst = NPC_OBS(inst);
#endif

    notify_illegal_inst(top);
    if (npc_state.state != NPC_RUNNING) return;

#ifdef CONFIG_PC_TRACE
    if (NPC_OBS(PCTrace_ifu_status) == IFU_PCTRACE_LOOKUP) {
        pctrace_record(NPC_OBS(PCTrace_fetch_pc));
    }
#endif
#ifdef CONFIG_STATISTICS
    statistics_sample(top);
#endif
#ifdef CONFIG_ITRACE
    itrace(top); 
#endif

#ifdef CONFIG_BTRACE
    btrace_sample(top);
#endif

#ifdef CONFIG_MTRACE
    mtrace(top);
#endif

#ifdef CONFIG_FTRACE
    ftrace(top);
#endif

    top->clock = 1;
    top->eval();

#ifdef CONFIG_FST_WAVE
    tfp->dump(sim_time++);
#endif

    top->clock = 0;
    top->eval();

#ifdef CONFIG_FST_WAVE
    tfp->dump(sim_time++);
#endif

    total_exec_cycles++;

#ifdef CONFIG_DIFFTEST
    if (committing && npc_state.state == NPC_RUNNING &&
        ref_difftest_exec != NULL) {
        commit_pc = commit_pc_current;
        if (dev_access) difftest_skip_ref();
        difftest(commit_next_pc_current, commit_inst);
        dev_access = false;
    }
    if (npc_state.state != NPC_RUNNING) return;

    uint32_t addr = (uint32_t)NPC_OBS(alu_result);
    if (NPC_OBS(inst_valid) && (NPC_OBS(ls_ren) || NPC_OBS(ls_wen)) &&
        !difftest_memory_addr(addr)) {
        dev_access = true;
    }
#endif

}

void execute_n_times(Vysyx_25110284* top, uint64_t n) {
    if (npc_state.state == NPC_END || npc_state.state == NPC_ABORT) {
        printf("Simulation has already ended.\n");
        return;
    }
    npc_state.state = NPC_RUNNING;
    for (uint64_t i = 0; i < n ; i++) {
        if(n <= 10){
            printf("step %llu: PC [0x%08x -> 0x%08x]\n",
                   (unsigned long long)(total_exec_cycles + 1),
                   NPC_OBS(pc), NPC_OBS(next_pc));
            
        }
        execute_once(top);
#ifdef CONFIG_DEVICE
        device_update();
#endif
        if (npc_state.state != NPC_RUNNING) break;
    }
    if (npc_state.state == NPC_RUNNING) npc_state.state = NPC_STOP;

    switch (npc_state.state) {
        case NPC_END:
            if (npc_state.halt_ret == 0) {
                printf("\033[1;32mHIT GOOD TRAP\033[0m at PC = 0x%08x\n", npc_state.halt_pc);
            }else{
                printf("\033[1;31mHIT BAD TRAP\033[0m at PC = 0x%08x, code: %d\n",
                       npc_state.halt_pc, npc_state.halt_ret);
            }
            break;

        case NPC_ABORT:
            printf("\033[1;31mNPC ABORT\033[0m at PC = 0x%08x\n", npc_state.halt_pc);
            printf("Check for Difftest mismatch or illegal instructions above.\n");
            break;

        case NPC_STOP:
            break;
    }
}
