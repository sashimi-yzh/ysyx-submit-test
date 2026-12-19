#include "npc.h"
#include "Vysyx_25110284___024root.h"

uint64_t boot_time_us = 0;
vector<uint32_t> pmem(102400000, 0);

uint64_t get_time_us() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000ULL + tv.tv_usec;
}

void reset(Vysyx_25110284* top) {
    int n = 10;
    top->reset = 1;
#ifdef CONFIG_FST_WAVE
    while (n > 0) {
        top->clock = 0; top->eval(); tfp->dump(sim_time++);
        top->clock = 1; top->eval(); tfp->dump(sim_time++);
        n--;
    }
    top->reset = 0;
    top->clock = 0; top->eval(); tfp->dump(sim_time++);
#else
    while (n > 0) {
        top->clock = 0; top->eval();
        top->clock = 1; top->eval();
        n--;
    }
    top->reset = 0;
    top->clock = 0; top->eval();
#endif
}

void notify_illegal_inst(Vysyx_25110284* top) {
    uint32_t mtvec =
        top->rootp->ysyx_25110284__DOT__csr_inst__DOT__mtvec;

    bool unhandled_illegal =
        NPC_OBS(inst_valid) &&
        NPC_OBS(exception_valid) &&
        (NPC_OBS(exception_cause) == 2) &&
        (mtvec == 0);

    if (!unhandled_illegal) return;

    printf("\033[1;31m[Runtime Error] Unhandled illegal instruction "
           "0x%08x at PC = 0x%08x (mtvec = 0)\033[0m\n",
           NPC_OBS(inst), NPC_OBS(pc));
    itrace(top);
    npc_state.state = NPC_ABORT;
    npc_state.halt_pc = NPC_OBS(pc);
}

long load_binary(const char *filename) {
    FILE *file = fopen(filename, "rb");
    if (!file) {
        cerr << "Error: Cannot open file " << filename << endl;
        exit(1);
    }
    size_t bytes_read = fread(pmem.data(), 1, pmem.size() * sizeof(uint32_t), file);
    cout << "\033[1;34mLoaded " << bytes_read << " bytes from " << filename << " into memory\033[0m" << endl;
    fclose(file);
    return (long)bytes_read;
}

extern "C" void notify_ebreak(int ebreak_code, int pc) {
    npc_state.state = NPC_END;
    npc_state.halt_pc = pc;
    npc_state.halt_ret = ebreak_code;
}

extern "C" int pmem_read_dpi(int raddr) {
    uint32_t addr = (uint32_t)raddr;

    int rdata = 0;

    if (addr == UART_ADDR + 5) {
        return uart_rx_available() ? 0x01010101 : 0;
    }
    if (addr == UART_ADDR) {
        return (int)uart_rx_read();
    }

    if (addr == KBD_ADDR) {
        return (int)i8042_data_port_base;
    }

    if (addr == VGACTL_ADDR) {
        return (int)vga_ctl[0]; 
    }
    if (addr == VGACTL_ADDR + 4) {
        return (int)vga_ctl[1];
    }

/*
    if (addr == UPTIME_LO_ADDR) {
        difftest_skip_ref();
        latch_uptime = get_time_us() - boot_time_us;
        rdata = (int)(latch_uptime & 0xffffffff);
    }
    if (addr == UPTIME_HI_ADDR) {
        difftest_skip_ref();
        rdata = (int)(latch_uptime >> 32);
    }
*/
    if (addr >= PMEM_BASE) {
        uint32_t offset = addr - PMEM_BASE;
        if ((offset >> 2) < pmem.size()) {
            rdata = pmem[offset >> 2];
        }
    }
    return rdata;
}

extern "C" void pmem_write_dpi(int waddr, int wdata, unsigned char wmask) {
    uint32_t addr = (uint32_t)waddr;


    if (addr == VGACTL_ADDR + 4) {
        vga_ctl[1] = (uint32_t)wdata;
        return;
    }

    if (addr >= FB_ADDR && addr < FB_ADDR + SCREEN_W * SCREEN_H * sizeof(uint32_t)) {
        uint32_t offset = (addr - FB_ADDR) >> 2;
        vga_vmem[offset] = (uint32_t)wdata; 
        return;
    }

    if (addr == UART_ADDR) {
        for (int i = 0; i < 4; i++) {
            if (wmask & (1 << i)) {
                char ch = (wdata >> (i * 8)) & 0xFF;
                putchar(ch); fflush(stdout);
            }
        }
        return;
    }
    if (addr >= PMEM_BASE) {
        uint32_t offset = addr - PMEM_BASE;
        if ((offset >> 2) < pmem.size()) {
            uint32_t &word = pmem[offset >> 2];
            for (int i = 0; i < 4; i++) {
                if (wmask & (1 << i)) {
                    word = (word & ~(0xFF << (i * 8))) | ((wdata >> (i * 8) & 0xFF) << (i * 8));
                }
            }
        }
    }
}

void itrace(Vysyx_25110284* top) {
    if (top->reset || !NPC_OBS(inst_valid)) {
        return;
    }

    char buf[128];
    uint32_t pc = NPC_OBS(pc);
    uint32_t inst = NPC_OBS(inst);
    disassemble(buf, sizeof(buf), (uint64_t)pc, (uint8_t *)&inst, 4);
    uint8_t *byte = (uint8_t *)&inst;
    printf("\033[1;33m[Itrace]\033[0m 0x%08x:  %02x %02x %02x %02x    \033[1;33m%-20s\033[0m\n", 
        pc, byte[0], byte[1], byte[2], byte[3], buf);
}

void mtrace(Vysyx_25110284* top) {
    if (!top->reset) {
        if (NPC_OBS(MTrace_lsu_complete) == LSU_ACCESS_LOAD) {
            printf("\033[1;36m[mtrace]\033[0m read  at 0x%08x\n",
                   (uint32_t)NPC_OBS(MTrace_addr));
        }
        if (NPC_OBS(MTrace_lsu_complete) == LSU_ACCESS_STORE) {
            printf("\033[1;35m[mtrace]\033[0m write at 0x%08x, data: 0x%08x, mask: 0x%02x\n",
                   (uint32_t)NPC_OBS(MTrace_addr),
                   (uint32_t)NPC_OBS(MTrace_wdata),
                   (uint8_t)NPC_OBS(MTrace_wmask));
        }
    }
}

void isa_reg_display() {
    if (g_top == NULL) {
        printf("Error: g_top_ptr is NULL\n");
        return;
    }
    const char *reg_name[16] = {
        "$0", "ra", "sp", "gp", "tp", "t0", "t1", "t2",
        "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5"
    };
    printf("\n------------------ Register File ------------------\n");
    for (int i = 0; i < 16; i++) {
        uint32_t val = g_top->rootp->ysyx_25110284__DOT__regfile_inst__DOT__rf[i];
        printf("%-3s: 0x%08x  ", reg_name[i], val);
        // 每 4 个换一行
        if ((i + 1) % 4 == 0) printf("\n");
    }
    printf("---------------------------------------------------\n");
}
