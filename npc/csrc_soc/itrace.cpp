#include "soc.h"

#ifdef CONFIG_SOC_ITRACE

#define CPU_ITRACE(name) \
  (top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__##name)

void soc_itrace(VysyxSoCFull *top) {
    if (!CPU_ITRACE(inst_valid)) {
        return;
    }

    uint32_t pc = CPU_ITRACE(pc);
    uint32_t inst = CPU_ITRACE(inst);
    char buf[128];

    disassemble(buf, sizeof(buf), pc, (uint8_t *)&inst, 4);
    uint8_t *byte = (uint8_t *)&inst;
    printf("\033[1;33m[Itrace]\033[0m 0x%08x:  "
           "%02x %02x %02x %02x    \033[1;33m%-20s\033[0m\n",
           pc, byte[0], byte[1], byte[2], byte[3], buf);
}

#endif
