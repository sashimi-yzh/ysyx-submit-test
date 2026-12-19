#include "soc.h"

#ifdef CONFIG_SOC_DIFFTEST
#include <elf.h>

static const char *difftest_elf = nullptr;

// RAM 在 RTL 内部。仅在出错时从 ELF 的可执行段读取对应地址的镜像指令。
static bool difftest_read_inst(uint32_t pc, uint32_t &inst) {
    if (pc >= FLASH_BASE && uint64_t(pc - FLASH_BASE) + 4 <= flash.size()) {
        inst = soc_read_word_flash(pc - FLASH_BASE);
        return true;
    }
    if (!difftest_elf) return false;
    FILE *fp = fopen(difftest_elf, "rb");
    if (!fp) return false;
    Elf32_Ehdr eh;
    bool found = false;
    if (fread(&eh, sizeof(eh), 1, fp) == 1 &&
        memcmp(eh.e_ident, ELFMAG, SELFMAG) == 0 &&
        eh.e_ident[EI_CLASS] == ELFCLASS32 && eh.e_phentsize == sizeof(Elf32_Phdr) &&
        fseek(fp, eh.e_phoff, SEEK_SET) == 0) {
        Elf32_Phdr ph;
        for (int i = 0; i < eh.e_phnum && fread(&ph, sizeof(ph), 1, fp) == 1; i++) {
            if (ph.p_type != PT_LOAD || !(ph.p_flags & PF_X) || pc < ph.p_vaddr) continue;
            uint64_t offset = pc - ph.p_vaddr;
            if (offset + sizeof(inst) > ph.p_filesz) continue;
            found = fseek(fp, ph.p_offset + offset, SEEK_SET) == 0 &&
                    fread(&inst, sizeof(inst), 1, fp) == 1;
            break;
        }
    }
    fclose(fp);
    return found;
}

#include "../include/difftest_check.h"

void difftest_skip_ref() {
    is_skip_difftest = true;
}

void (*ref_difftest_memcpy)(uint32_t addr, void *buf, size_t n, bool direction) = NULL;
void (*ref_difftest_regcpy)(void *dut, bool direction) = NULL;
void (*ref_difftest_exec)(uint64_t n) = NULL;
void (*ref_difftest_init)(int port) = NULL;

void soc_to_nemu_state(CPU_state *s) {
    s->pc = g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__next_pc;
    for (int i = 0; i < 16; i++) {
        s->gpr[i] = g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__regfile_inst__DOT__rf[i];
    }
     s -> mstatus = g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__csr_inst__DOT__mstatus;
     s -> mtvec = g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__csr_inst__DOT__mtvec;
     s -> mepc = g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__csr_inst__DOT__mepc;
     s -> mcause = g_top->rootp->ysyxSoCFull__DOT__asic__DOT__cpu__DOT__cpu__DOT__csr_inst__DOT__mcause;
}

void init_difftest(char *ref_so_file, long img_size, const char *elf_file) {
    difftest_elf = elf_file;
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

    // 同步整个 Flash 后端，镜像之外的 0xff 也与 DUT 一致。
    ref_difftest_memcpy(FLASH_BASE, flash.data(), flash.size(), true);

    CPU_state cpu;
    soc_to_nemu_state(&cpu);
    cpu.pc = FLASH_BASE;
    ref_difftest_regcpy(&cpu, true);

    printf("\033[1;32m[Difftest] Initialized with %s\033[0m\n", ref_so_file);
}

void difftest(uint32_t dut_pc, uint32_t commit_inst) {
    CPU_state ref_regs;
    CPU_state dut_regs;

    if (ref_difftest_exec == NULL) return;   // 没接 difftest 就什么都不做

    if (is_skip_difftest) {
        soc_to_nemu_state(&dut_regs);
        dut_regs.pc = dut_pc;
        ref_difftest_regcpy(&dut_regs, true);
        is_skip_difftest = false;
        return;
    }
    ref_difftest_exec(1);
    ref_difftest_regcpy(&ref_regs, false);

    soc_to_nemu_state(&dut_regs);
    dut_regs.pc = dut_pc;

    if (!difftest_check_regs(commit_pc, commit_inst, ref_regs, dut_regs)) {
        SoC_state.state = SoC_ABORT;
        SoC_state.halt_pc = commit_pc;
    }
}

#endif // CONFIG_SOC_DIFFTEST
