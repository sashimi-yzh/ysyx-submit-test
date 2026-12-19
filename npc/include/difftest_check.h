#pragma once

#include <stdint.h>
#include <stdio.h>

static inline void difftest_print_inst(const char *label, uint32_t pc, uint32_t inst) {
    char buf[128];
    disassemble(buf, sizeof(buf), pc, reinterpret_cast<uint8_t *>(&inst), sizeof(inst));
    printf("%-9s 0x%08x: %08x  %s\n", label, pc, inst, buf);
}

static inline void difftest_print_next(const char *label, uint32_t pc) {
    uint32_t inst;
    if ((pc & 3) || !difftest_read_inst(pc, inst)) {
        printf("%-9s 0x%08x: <unavailable>\n", label, pc);
        return;
    }
    difftest_print_inst(label, pc, inst);
}

// 使用本次比对的 DUT 快照。REF 的 regcpy 只提供 GPR 和 PC。
static inline bool difftest_check_regs(uint32_t commit_pc, uint32_t commit_inst,
                                       const CPU_state &ref, const CPU_state &dut) {
    static const char *const names[] = {
        "zero", "ra", "sp", "gp", "tp", "t0", "t1", "t2",
        "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5"
    };
    const char *name = "Next PC";
    uint32_t expected = ref.pc;
    uint32_t actual = dut.pc;
    if (expected == actual) {
        int i = 0;
        while (i < 16 && ref.gpr[i] == dut.gpr[i]) i++;
        if (i == 16) return true;
        name = names[i];
        expected = ref.gpr[i];
        actual = dut.gpr[i];
    }

    printf("\033[1;31m[DiffTest] Check failed at Instruction PC = 0x%08x\033[0m\n", commit_pc);
    printf("%s mismatch! REF expect 0x%08x, DUT got 0x%08x\n", name, expected, actual);
    difftest_print_inst("Current", commit_pc, commit_inst);
    difftest_print_next("REF next", ref.pc);
    difftest_print_next("DUT next", dut.pc);
    printf("DUT registers:\n");
    for (int i = 0; i < 16; i++) {
        printf("%-8s0x%08x\n", names[i], dut.gpr[i]);
    }
    printf("pc      0x%08x\n", dut.pc);
    printf("mstatus 0x%08x\n", dut.mstatus);
    printf("mtvec   0x%08x\n", dut.mtvec);
    printf("mepc    0x%08x\n", dut.mepc);
    printf("mcause  0x%08x\n", dut.mcause);
    return false;
}
